# TransitionFX Quick Start Guide

---

## 目次

1. [プリセットの作成](#step-1-プリセットの作成)
2. [初期化](#step-2-初期化)
3. [BPからの呼び出し方](#step-3-bpからの呼び出し方)
4. [ロード画面への応用](#step-4-ロード画面への応用)
5. [デバッグ方法](#step-5-デバッグ方法)
6. [イベント（デリゲート）の活用](#step-6-イベントデリゲートの活用)

---

## Step 1: プリセットの作成

TransitionFX では、遷移エフェクトの設定を **DataAsset（Transition Preset）** として管理します。
まず最初にこのアセットを作成します。

### 作成手順

1. コンテンツブラウザで右クリック → `Miscellaneous` → `Transition Preset` を選択
2. アセット名を設定（例: `DA_FadeToBlack`、`DA_Iris` など）

> `Data Asset` を作成してクラス一覧から `TransitionPreset` を選択する方法でも作成できます。

<!-- IMAGE: quickstart_create_data_asset.png - Content Browser で Transition Preset を作成する手順のスクリーンショット -->

### 設定項目

**基本設定（必須）**

| プロパティ | 説明 | 推奨値 |
| :--- | :--- | :--- |
| `Effect Class` | 使用するエフェクトのクラス | `PostProcessTransitionEffect`（既定値。UMG/Slate UI も覆う場合は `WidgetTransitionEffect`。[UMG/Slate UI ごと覆いたい場合](#umgslate-ui-ごと覆いたい場合)を参照） |
| `Transition Material` | 遷移に使用するマテリアル | `MI_Transition_Fade`、`MI_Transition_Iris`、`MI_Transition_Diamond` など（同梱プリセットが使用しているインスタンス）。ウィジェットレイヤー版プリセットでは対応する `MI_Widget_*` インスタンスを使用 |
| `Default Duration` | 遷移の長さ（秒） | `1.0` |

**動作設定**

| プロパティ | 説明 | 推奨値 |
| :--- | :--- | :--- |
| `bOverrideTransitionColor` / `Transition Color` | 有効にすると、呼び出し側でオーバーライドしなくても `Transition Color` をマテリアルの `FadeColor` に適用する（例: 白へのフェード） | オフ（黒） |
| `Easing Type` | 進行度に適用するイージング関数 | `Linear`（シンプルなフェードなら十分） |
| `Progress Curve` | カスタムイージング用の FloatCurve（`Custom` 選択時のみ表示） | 任意 |
| `bAutoBlockInput` | 遷移中にプレイヤーの移動入力と視点入力を無視し、HUD を非表示にする | `True` 推奨（デフォルト） |
| `bTickWhenPaused` | ポーズ中でも遷移を動作させる | `True`（デフォルト）。ポーズ中は遷移も止めたい場合は `False` |
| `Priority` | PostProcess の描画優先度（ウィジェットレイヤー版では使用されない） | `1000`（デフォルト） |
| `Widget ZOrder` | フルスクリーンオーバーレイの重ね順（ウィジェットレイヤー版でのみ使用） | `10000`（デフォルト）。自作 UI がこれより大きい Z-order を使う場合は上げる |

**オーディオ設定（任意）**

| プロパティ | 説明 |
| :--- | :--- |
| `Transition Sound` | 遷移開始時に再生する Sound アセット |
| `Sound Volume` | 音量（デフォルト: `1.0`） |
| `Sound Pitch` | ピッチ（デフォルト: `1.0`） |

![TransitionPreset の詳細パネルのスクリーンショット](images/quickstart_preset_settings.png)

再生せずにプリセットを確認するには、右クリックして `Asset Actions` > `Validate Assets` を選びます（保存時にも実行されます）。エラーは再生やアニメーションができない設定を示します：Effect Class や Transition Material の未設定、マテリアルに `Progress` パラメータがない、Effect Class とドメインが合わないマテリアル。警告は効果のない設定を示します（`FadeColor` のないマテリアルでの `bOverrideTransitionColor`、Progress Curve のない `Custom Curve` イージングなど）。

### 設定例：シンプルなフェードアウト

```
DA_FadeToBlack
├─ Effect Class        : PostProcessTransitionEffect
├─ Transition Material : MI_Transition_Fade
├─ Default Duration    : 1.0
├─ Easing Type         : EaseInOutSine
├─ bAutoBlockInput     : True
└─ bTickWhenPaused     : True
```

> **Tip**
> マテリアルには `Progress` という名前のスカラーパラメータが必須です。
> このパラメータが存在しない場合、遷移はアニメーションしません（エラーログが出力されます）。

### カスタムイージングカーブの使用

カスタムイージングカーブを作成する手順：

1. コンテンツブラウザで右クリック → `Miscellaneous` → `Curve` → `CurveFloat` を選択
2. アセットに名前を付ける（例: `C_CustomEase`）
3. カーブエディタを開いてキーフレームを作成 — X 軸は時間（0.0〜1.0）、Y 軸はイージング後の進行度（0.0〜1.0）を表します
4. `TransitionPreset` で `Easing Type` を `Custom` に設定
5. `Progress Curve` プロパティが表示されるので、作成した `CurveFloat` アセットを割り当てます

### トランジションの効果音設定

トランジションに効果音を付ける方法：

1. `TransitionPreset` の **Audio**セクションで、`Transition Sound` に Sound アセット（`USoundWave` や `USoundCue`）を割り当てます
2. `Sound Volume` と `Sound Pitch` を必要に応じて調整します
3. トランジション開始時にサウンドが自動再生され、トランジションがキャンセルされた場合は自動停止します

> **Tip**
> 各プリセットはそれぞれ独自のオーディオ設定を持っています。異なるプリセットに異なるサウンドを割り当てることができます（例: Iris には「シュー」、Pixelate には「カチッ」）。
> オーディオは Fire-and-Forget で動作し、サブシステムがオーディオコンポーネントのライフサイクルを自動管理します。

---

## Step 2: 初期化

`UTransitionManagerSubsystem` は **GameInstance サブシステム**として動作するため、エンジン起動時に自動で初期化されます。コンソールコマンドの登録やデフォルトアセットのロードはすべて自動で行われるため、特別なセットアップは不要です。

唯一、**手動で行うべき初期化はシェーダーのプリロード**です。

### なぜプリロードが必要か

Unreal Engine はシェーダーを**初回使用時にコンパイル**します。何もしないと、ゲーム中に初めて遷移が再生されたタイミングで一瞬カクつく（ヒッチ）が発生することがあります。`PreloadTransitionPresets` を呼ぶことで、このコンパイルをゲーム起動時に済ませておけます。

### 実装方法

**Blueprint**

`GameInstance` の `Init` イベント、または最初のレベルの `BeginPlay` でノードを呼び出します。

![GameInstance Init での PreloadTransitionPresets ノードの Blueprint スクリーンショット](images/quickstart_preload_bp.png)

```
Event Init (GameInstance)
└─ Get Game Instance Subsystem (TransitionManagerSubsystem)
    └─ Preload Transition Presets
        └─ Presets: [DA_FadeToBlack, DA_Iris, ...]
```

**C++**

```cpp
void UMyGameInstance::Init()
{
    Super::Init();

    UTransitionManagerSubsystem* TransitionSystem = GetSubsystem<UTransitionManagerSubsystem>();
    if (TransitionSystem)
    {
        TArray<UTransitionPreset*> Presets = { FadePreset, IrisPreset };
        TransitionSystem->PreloadTransitionPresets(Presets);
    }
}
```

### メモリを節約したい場合：非同期プリロード

プリセットをソフト参照で管理している場合や、ローディング画面中にバックグラウンドでシェーダーを準備したい場合は `AsyncLoadTransitionPresets` を使用します。

```
ローディング画面 BeginPlay
└─ Async Load Transition Presets
    ├─ Soft Presets: [DA_FadeToBlack (Soft), DA_Iris (Soft), ...]
    └─ On Complete → プリセットを GameInstance の変数に保存 → ゲーム本編へ遷移（Open Level など）
```

ロードしたプリセットを TransitionFX がメモリに保持し続けることはありません。上の GameInstance の変数のように自分でハード参照を持っていないと、レベルが切り替わるときに再びアンロードされることがあります。

`FTransitionPreloadCompleteDelegate` はダイナミックデリゲートのため、`BindDynamic` で `UFUNCTION` にバインドしてください（ダイナミックデリゲートでは `CreateLambda` は使えません）。

```cpp
// クラス宣言側:
//   UFUNCTION() void HandleTransitionsReady();  // シェーダー準備完了 → ゲーム本編へ

TArray<TSoftObjectPtr<UTransitionPreset>> SoftPresets = { SoftFadePreset, SoftIrisPreset };

FTransitionPreloadCompleteDelegate OnComplete;
OnComplete.BindDynamic(this, &UMyGameInstance::HandleTransitionsReady);
TransitionSystem->AsyncLoadTransitionPresets(SoftPresets, OnComplete);
```

### 自動で行われること（対応不要）

| 処理 | タイミング |
| :--- | :--- |
| `TransitionFX.ForceClear` コンソールコマンドの登録 | プラグインのモジュール読み込み時 |
| デフォルトフェードプリセット `DA_FadeToBlack`（および参照先マテリアル）のロード | サブシステム初期化時 |
| レベル遷移後の自動フェードイン準備 | `PostLoadMapWithWorld` に自動バインド |

> **Tip**
> プリロードに渡すプリセットは「ゲーム序盤に必ず使う」ものに絞るのがおすすめです。
> すべてのプリセットを渡すと起動時の負荷が増えます。メモリが気になる場合は非同期プリロードを使い、必要なタイミングでロードする設計にしましょう。

---

## Step 3: BPからの呼び出し方

基本的な使い方は **`Play Transition And Wait`** ノードを呼ぶだけです。
フェードアウト・フェードインはどちらも同じプリセットを使い、`Mode` ピンで切り替えます。

### 基本パターン：フェードアウト → 処理 → フェードイン

![フェードアウト → 処理 → フェードインの Blueprint グラフ全体](images/quickstart_fadeout_fadein_bp.png)

最もよく使う構成です。画面を暗転させてから処理を行い、フェードインで戻します。

```
[任意のイベント]
    │
    ▼
Play Transition And Wait
├─ Preset    : DA_FadeToBlack
├─ Mode      : Forward（フェードアウト）
├─ Play Speed: 1.0
└─ bInvert   : False
    │
    ▼（Completed）
【任意の処理：アクターのスポーン、UI切り替えなど】
    │
    ▼
Play Transition And Wait
├─ Preset    : DA_FadeToBlack
├─ Mode      : Reverse（フェードイン）
├─ Play Speed: 1.0
└─ bInvert   : False
    │
    ▼（Completed）
【完了後の処理】
```

> **Tip**
> フェードアウトが完了した後も、エフェクトはフェードインが始まるまで画面を完全に覆ったまま残ります（`bAutoBlockInput` が有効なら入力もブロックされたまま）。そのため、処理中に背後が見えることはありません。エフェクトはフェードインの完了時に取り除かれます。フェードインしない場合は `Stop Transition` を呼んで、覆っているエフェクトを取り除いてください。

### 秒数で再生時間を指定したい場合

`Play Speed` ではなく具体的な秒数で指定したい場合は **`Play Transition And Wait With Duration`** を使います。

```
Play Transition And Wait With Duration
├─ Preset   : DA_FadeToBlack
├─ Mode     : Forward
└─ Duration : 2.0
```

### ランダムなエフェクトを使いたい場合

複数のプリセットからランダムに再生したい場合は **`Play Random Transition And Wait`** を使います。

```
Play Random Transition And Wait
├─ Presets   : [DA_Iris, DA_Diamond, DA_Spiral]
├─ Mode      : Forward
└─ Play Speed: 1.0
```

### レベル遷移をシームレスに行いたい場合

![Open Level With Transition And Wait ノード](images/quickstart_open_level_bp.png)

フェードアウト → レベルオープン → フェードインを 1 ノードで完結させたい場合は **`Open Level With Transition And Wait`** を使います。

```
Open Level With Transition And Wait
├─ Level Name: MainLevel
├─ Preset    : DA_FadeToBlack
└─ Duration  : 1.0
    │
    ▼（Completed）
【呼び出し元での後処理があれば記述】
```

> **注意**
> `Completed` ピンは**フェードアウトが完了した時点（レベルが開く直前）**で発火します。
> 新レベルのロード完了を待つものではありません。新レベル側でのフェードインは `PostLoadMapWithWorld` を通じて自動的に開始されます。

### プリセット不要で素早くフェードしたい場合

DataAsset を作らずに手軽にフェードしたい場合は **`Quick Fade To Black`**/ **`Quick Fade From Black`** が使えます。

```
Quick Fade To Black   ── Duration: 1.0
Quick Fade From Black ── Duration: 1.0
```

> **Tip**
> `Quick Fade` は内部的にデフォルトの `DA_FadeToBlack` を使用します。
> 黒フェード以外のエフェクトが必要な場合は、専用の DataAsset を作成して `Play Transition And Wait` を使ってください。

> **注意**
> `Quick Fade To Black` と `Quick Fade From Black` は**完了を待たない（Fire-and-Forget）** 関数です。遷移を開始しますが、**完了まで待機しません**。フェード完了後にロジックを実行する必要がある場合は、代わりに `Play Transition And Wait` を使用するか、`OnTransitionCompleted` デリゲートにバインドしてください。

### マテリアルパラメータを動的に変えたい場合

`Override Params` ピンに `FTransitionParameters` 構造体を渡すことで、プリセットのマテリアルパラメータを実行時に上書きできます。

```
[Make TransitionParameters]
├─ Scalar Params : { "Angle" → 90.0 }          ← 例: Linear Wipe
└─ Vector Params : { "FadeColor" → LinearColor(Red) }
    │
    ▼
Play Transition And Wait
└─ Override Params: ↑
```

### トランジションの色を変更する

デフォルトではトランジションは黒にフェードします。色を変更する（例: 白）方法は 2 つあります。

**プリセットごとに指定する:** プリセットの `bOverrideTransitionColor` を有効にし、`Transition Color` を設定します。そのプリセットを使うすべての呼び出しにこの色が適用され、ピンを追加で繋ぐ必要はありません。

**呼び出しごとに指定する:** `Override Params` で `FadeColor` ベクターパラメータを渡します：

```
[Make TransitionParameters]
└─ Vector Params : { "FadeColor" → LinearColor(1.0, 1.0, 1.0, 1.0) }  ← 白
    │
    ▼
Play Transition And Wait
└─ Override Params: ↑
```

> **Tip**
> 両方を設定した場合は、`Override Params` で渡した `FadeColor` がプリセットの `Transition Color` より優先されます。

### カスタムテクスチャマスクを使用する

`TextureMask` エフェクトを使うと、グレースケールテクスチャでトランジションの進行順序を制御できます：

1. マスクテクスチャをインポートします（グレースケール。黒=遷移開始、白=遷移終了）
2. **重要:** テクスチャのインポート設定で **sRGB のチェックを外し**、圧縮設定を **Masks (no sRGB)** または **Grayscale**に設定してください
3. 同梱の `DA_TextureMask` プリセットを使用します（または `MI_Transition_TextureMask` マテリアルを使ったプリセットを作成します）
4. `Override Params` でテクスチャを渡します：

```
[Make TransitionParameters]
└─ Texture Params : { "MaskTexture" → T_MyCustomMask }
    │
    ▼
Play Transition And Wait
├─ Preset         : DA_TextureMask
└─ Override Params: ↑
```

### bInvert パラメータの意味

`Play Transition And Wait` の `bInvert` ピンはトランジションマスクを反転させます：
- **`bInvert = false`（デフォルト）:** トランジションは通常通り進行します（画面が徐々に覆われる）。
- **`bInvert = true`:** マスクが反転し、覆われる部分と見える部分が入れ替わります。そのため `Forward` のトランジションは覆われた状態から始まり、シーンが**見えるようになります**。

例えば、`Forward` の Iris は中央から広がる円で画面を覆います。`bInvert = true` にすると、覆われた状態から始まり、中央から円形の穴が開きます。`Reverse` と `bInvert = true` の組み合わせでは、その穴が端から中央へ閉じます（昔ながらのアイリスアウト）。4 通りの組み合わせは [トランジションモード](../README.ja.md#トランジションモード-forward--reverse--invert) の表を参照してください。

> **Tip**
> `bInvert` と `Mode: Reverse` は異なる概念です：
> - `Mode` は **進行の方向**（0→1 vs 1→0）を制御します。
> - `bInvert` はマスクが**画面のどの部分を覆うか**を制御します。

### エディタプレビューツール

Play モードに入らずに、エディタ上で直接トランジションエフェクトをプレビューできます。
**Tools > TransitionFX > TransitionFX Preview**からプレビューパネルにアクセスしてください。

操作方法（再生コントロール、GIF キャプチャ、ビューポート設定）の詳細は [TransitionFX Preview Tool Manual](TransitionFX_PreviewTool_Manual.md)（英語）を参照してください。

> **注意**
> プレビューツールは PostProcess ボリューム経由で描画するため、一覧に表示されるのは `MI_Transition_*` のみです。ウィジェットレイヤー版のマテリアル（`MI_Widget_*`）はプレビューできないので、`DA_Widget_*` プリセットは PIE で確認してください。

### UMG/Slate UI ごと覆いたい場合

PostProcess 版のプリセット（`DA_*`）は UMG/Slate ウィジェットの下に描画されるため、遷移中も HUD やメニューは見えたままです。UI ごと覆いたい場合は **ウィジェットレイヤー版プリセット**（`DA_Widget_*`、エフェクトクラス `WidgetTransitionEffect`）を使います。ノードやピンはまったく同じです。

```
Play Transition And Wait
├─ Preset : DA_Widget_Fade   ← DA_Fade の代わりに指定
└─ Mode   : Forward
```

ウィジェットレイヤー版は 20 エフェクトで利用できます。一覧と制約は README の [ウィジェットレイヤー版](../README.ja.md#ウィジェットレイヤー版) を参照してください。

### 複数のトランジションを連続再生したい場合

トランジションを連続させたい場合（例: Fade → Hexagon）は、`TransitionSequence` アセット（右クリック → `Miscellaneous` → `Transition Sequence`）を作成し、 **`Play Sequence And Wait`** で再生します。エントリの設定、ループ、シーケンスのイベントについては README の [トランジションシーケンス](../README.ja.md#トランジションシーケンス) を参照してください。

---

## Step 4: ロード画面への応用

レベルのロードやアクターの大量スポーンなど、**プレイヤーに見せたくない重い処理**を画面を隠したまま行いたい場合のワークフローです。`bHoldAtMax` と `Release Hold` を組み合わせることで実現できます。

### 仕組み

通常の遷移は進行度が 1.0 に達すると自動的に完了しますが、`bHoldAtMax = true` にすることで**進行度 1.0（画面が完全に覆われた状態）で一時停止（ホールド）** させることができます。ホールド中は入力もブロックされたままです。

準備が整ったら `Release Hold` を呼ぶことで Forward 遷移が完了状態に移行します（画面は覆われたままです）。その後、手動で `Play Transition And Wait`（Mode: Reverse）を呼び出すことでフェードインを行います。ホールド中に `Reverse Transition` を直接呼ぶ方法もあり、この場合は `Release Hold` なしでホールド中のエフェクトがそのままフェードインします。

> **補足**
> PostProcess のプリセット（`DA_*`）では、ホールドは別のレベルに引き継がれません（ホールド中の `DA_Widget_*` は、`Reverse Transition` か `Stop Transition` を呼ぶまで新しいレベルでも画面に残ります）。`Open Level` によるレベルの切り替えを隠すには、代わりに [`Open Level With Transition And Wait`](#レベル遷移をシームレスに行いたい場合) を使ってください。

### 実装ワークフロー

<!-- IMAGE: quickstart_hold_workflow_bp.png - bHoldAtMax + ReleaseHold を使ったロード画面パターンの Blueprint ワークフロー -->

```
[ロード開始イベント]
    │
    ▼
Get Game Instance Subsystem (TransitionManagerSubsystem)
    │
    ▼
Start Transition
├─ Preset     : DA_FadeToBlack
├─ Mode       : Forward
├─ Play Speed : 1.0
└─ bHoldAtMax : True  ← ここがポイント
    │
    ▼（OnTransitionHoldStarted 発火）
【バックグラウンド処理】
├─ レベルのストリーミングロード
├─ アクターのスポーン
└─ データの初期化など
    │
    ▼（処理完了）
Release Hold
    │
    ▼
Play Transition And Wait
├─ Preset : DA_FadeToBlack
└─ Mode   : Reverse  ← フェードインは手動で呼ぶ
    │
    ▼（Completed）
```

### イベントでホールドを検知する

ホールド状態に入ったタイミングは `OnTransitionHoldStarted` デリゲートで取得できます。ポーリングではなくイベントドリブンで実装したい場合に使用します。

```
[BeginPlay などで事前にバインド]
    │
    ▼
Get Game Instance Subsystem (TransitionManagerSubsystem)
    └─ Bind Event to OnTransitionHoldStarted
        └─ [バックグラウンド処理を開始するカスタムイベント]
```

### C++ での実装例

```cpp
// 1. バインドは StartTransition より前に行う
TransitionSystem->OnTransitionHoldStarted.AddDynamic(this, &UMyClass::OnHoldStarted);

// 2. ホールド付きで遷移を開始
TransitionSystem->StartTransition(FadePreset, ETransitionMode::Forward, 1.0f, false, true);

// 3. ホールド後にバックグラウンド処理 → ReleaseHold → フェードイン
void UMyClass::OnHoldStarted()
{
    // バックグラウンド処理...

    TransitionSystem->ReleaseHold();
    TransitionSystem->StartTransition(FadePreset, ETransitionMode::Reverse, 1.0f, false, false);
}
```

> **注意**
> `Release Hold` を呼び忘れると画面が永遠に暗転したままになります。
> 万が一スタックした場合は、コンソール（`@` または `~` キー）で `TransitionFX.ForceClear` を実行することで強制復旧できます。

---

## Step 5: デバッグ方法

### スタックの症状と原因

| 症状 | 主な原因 |
| :--- | :--- |
| 画面が真っ暗なまま何も起きない | `bHoldAtMax = true` で `Release Hold` を呼び忘れた |
| フェードアウト後に画面が黒いまま | フェードアウト（Forward）が完了した後にフェードインも `Stop Transition` も呼ばれていない（完了したフェードアウトは意図的に画面を覆い続けます） |
| 画面が暗転したまま入力を受け付けない | `bAutoBlockInput = true` の状態で遷移が中断された |
| 遷移が途中で止まって進まない | `Stop Transition` が意図せず呼ばれた、または `Play Speed` が極端に小さい |

### 復旧方法 1：コンソールコマンド（開発・QA 向け）

ゲーム実行中にコンソールウィンドウ（`@` または `~` キー）を開き、以下のコマンドを入力します。

<!-- IMAGE: quickstart_forceclear_console.png - コンソールで TransitionFX.ForceClear コマンドを実行している画面 -->

```
TransitionFX.ForceClear
```

これにより以下がすべてリセットされます。

- 現在の遷移エフェクトの破棄
- トランジションがブロックした入力の解除
- 再生中のサウンドの停止
- すべての遷移フラグのリセット（`bIsTransitionActive`、`bIsHolding` など）

> **Tip**
> QA テスターには必ずこのコマンドを周知しておきましょう。
> 画面が暗転してスタックした際に自力で復旧できるため、バグレポートの質が上がります。

### 復旧方法 2：`Force Clear` BPノードをデバッグ UI に組み込む

コンソールを使えない環境（コンシューマ向けビルドやコンソール機でのデバッグなど）では、`Force Clear` ノードをデバッグ用の UI・入力に仕込んでおくと便利です。

**特定のキー入力でリセットする**

```
Event [Cheat Key / Debug Input]
    │
    ▼
Get Game Instance Subsystem (TransitionManagerSubsystem)
    │
    ▼
Force Clear
```

**デバッグ用ウィジェットのボタンに割り当てる**

```
[Button: "Force Clear Transition"] OnClicked
    │
    ▼
Get Game Instance Subsystem (TransitionManagerSubsystem)
    │
    ▼
Force Clear
```

> **注意**
> `Force Clear` は遷移の完了を待たず即座に状態を破棄します。`OnTransitionCompleted` は発火しません。
> ゲームロジックが `OnTransitionCompleted` の発火を前提としている場合、`Force Clear` 後に手動で後続処理を呼ぶ必要があります。

### `Force Clear` と `Stop Transition` の違い

| | `Stop Transition` | `Force Clear` |
| :--- | :--- | :--- |
| エフェクトの後処理 | 正常にクリーンアップする | 即座に破棄する |
| 入力ブロックの解除 | トランジションがブロックした分を解除する | トランジションがブロックした分を解除する |
| サウンドの停止 | 停止する | 停止する |
| `OnTransitionCompleted` の発火 | しない | しない |
| フェードアウトが完了したレベル遷移 | 続行する | キャンセルする |
| 次のレベルロード時に予定されたフェードイン | フェードアウトの完了後は残る | キャンセルする |
| 主な用途 | 通常の停止処理 | 緊急リセット・デバッグ |

---

## Step 6: イベント（デリゲート）の活用

`TransitionManagerSubsystem` には遷移用の 5 つのデリゲートが用意されており、遷移のタイミングに合わせてゲームロジックを実行できます（シーケンス用にはさらに `OnSequenceCompleted` と `OnSequenceStepChanged` があります。README の [トランジションシーケンス](../README.ja.md#トランジションシーケンス) を参照）。

| デリゲート | 発火タイミング |
| :--- | :--- |
| `OnTransitionStarted` | `StartTransition` が呼ばれ、遷移が開始した直後 |
| `OnTransitionCompleted` | 遷移の進行度が完了値（Forward: `1.0` / Reverse: `0.0`）に達したとき |
| `OnTransitionHoldStarted` | `bHoldAtMax = true` の状態で進行度が `1.0` に達し、ホールドに入ったとき |
| `OnTransitionProgressChanged` | 遷移がアクティブな間、毎ティックでイージング適用済みの進捗値（0.0〜1.0）を通知 |
| `OnProgressThresholdReached` | `AddProgressThreshold` で登録した閾値を進捗が超えた際に1回だけ発火 |

### バインド方法

デリゲートは `GameInstance` の `Init` や、レベルの `BeginPlay` など**遷移が起きる前**にバインドしておきます。

**Blueprint**

```
Event BeginPlay（または GameInstance Init）
    │
    ▼
Get Game Instance Subsystem (TransitionManagerSubsystem)
    ├─ Bind Event to OnTransitionStarted          → [カスタムイベント: On Started]
    ├─ Bind Event to OnTransitionCompleted        → [カスタムイベント: On Completed]
    ├─ Bind Event to OnTransitionHoldStarted      → [カスタムイベント: On Hold]
    ├─ Bind Event to OnTransitionProgressChanged  → [カスタムイベント: On Progress (float)]
    └─ Bind Event to OnProgressThresholdReached   → [カスタムイベント: On Threshold (float)]
```

**C++**

```cpp
TransitionSystem->OnTransitionStarted.AddDynamic(this, &UMyClass::OnTransitionStarted);
TransitionSystem->OnTransitionCompleted.AddDynamic(this, &UMyClass::OnTransitionCompleted);
TransitionSystem->OnTransitionHoldStarted.AddDynamic(this, &UMyClass::OnTransitionHoldStarted);
TransitionSystem->OnTransitionProgressChanged.AddDynamic(this, &UMyClass::OnProgressChanged);
TransitionSystem->OnProgressThresholdReached.AddDynamic(this, &UMyClass::OnThresholdReached);
```

### ユースケース例

**OnTransitionStarted：遷移開始と同時に HUD を非表示にする**

遷移アニメーション中に HUD が残って見えてしまうのを防ぐ用途です。

```
OnTransitionStarted
    │
    ▼
Set Visibility (HUD Widget)
└─ Visibility: Hidden
```

> **Tip:** HUD をトランジションで覆いたいだけなら、このパターンの代わりにウィジェットレイヤー版プリセット（`DA_Widget_*`、`WidgetTransitionEffect`）を使えます。オーバーレイは UMG/Slate UI の上に描画されます。README の [ウィジェットレイヤー版](../README.ja.md#ウィジェットレイヤー版) を参照してください。

**OnTransitionCompleted：フェードアウト完了後にレベルの状態を切り替える**

`Play Transition And Wait`（Mode: Forward）の `Completed` ピンと同等ですが、デリゲートを使うことで呼び出し元と処理を分離できます。

```
OnTransitionCompleted
    │
    ▼
Branch（現在のゲームステートが "FadingOut" か判定）
├─ True  → Spawn New Level Actors / Switch Game State
│               │
│               ▼
│           Play Transition And Wait (Mode: Reverse)
└─ False → 何もしない
```

**OnTransitionHoldStarted：ホールド中にロード進捗 UI を表示する**

`bHoldAtMax = true` で画面が覆われたタイミングでローディングスピナーを出す例です。

```
OnTransitionHoldStarted
    │
    ▼
Set Visibility (Loading Spinner)  ── Visible
    │
    ▼
[非同期ロード処理を開始]
    │
    ▼（ロード完了）
Set Visibility (Loading Spinner)  ── Hidden
    │
    ▼
Release Hold
    │
    ▼
Play Transition And Wait (Mode: Reverse)
```

### 注意点

> **`OnTransitionCompleted` は Forward・Reverse どちらの完了でも発火します。**
> 複数の遷移が前後して実行される場合、どちらの完了に反応しているかをゲームステートなどで区別する必要があります。

> **バインドしたデリゲートは使い終わったら必ず `Remove` してください。**
> 特にレベル Blueprint でバインドした場合、レベルが再ロードされるたびに重複バインドが発生する可能性があります。`GameInstance` 側でバインドする設計にするか、`Remove Dynamic` で明示的に解除することを推奨します。