<p align="center">
  <img src="docs/images/header.webp" alt="TransitionFX – Transition Manager & Effects Library" width="100%">
</p>

# TransitionFX

[![Available on Fab](https://img.shields.io/badge/Fab-Available-0096FF?style=flat&logo=epicgames&logoColor=white)](https://www.fab.com/listings/82f9a51f-52e6-4a01-a637-43a4dac76c0a)
[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.5%2B-black?style=flat&logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![Version](https://img.shields.io/badge/Version-1.8.1-brightgreen?style=flat)](CHANGELOG.md)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow?style=flat)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Win64%20%7C%20Linux-blue?style=flat)](Plugins/TransitionFX/TransitionFX.uplugin)
[![Blueprint](https://img.shields.io/badge/Blueprint-Ready-9B59B6?style=flat&logo=unrealengine&logoColor=white)](https://www.fab.com/listings/82f9a51f-52e6-4a01-a637-43a4dac76c0a)
[![Sponsor](https://img.shields.io/badge/Sponsor-EmbarrassingMoment-ff69b4?style=flat&logo=github-sponsors&logoColor=white)](https://github.com/sponsors/EmbarrassingMoment)

> English version is available here → [README.md](README.md)

## 概要
TransitionFXは、Unreal Engine 5向けの軽量かつ高度なプロシージャル画面遷移システムです。
テクスチャを使用せず、SDF（Signed Distance Field）計算に基づいた高品質なトランジションを描画し、ブループリントからたった1つのノードで実装可能です。

## 設計思想
TransitionFXは、**インディーや小規模チームの開発者が、制作中のゲームに後から遷移エフェクトを簡単に追加できる**ことを最優先に設計されています。専任のテクニカルアーティストがいなくても、追加のコードをほとんど書くことなく、ゲームにクオリティの高いトランジションを組み込むことを可能にすることを目標にしました。

---

### データ駆動設計

エフェクトの種類・持続時間・イージング・音声など、遷移に関するすべての設定を **Transition Preset（Data Asset）** に集約しています。ブループリントからは `Play Transition And Wait` ノードにプリセットを渡すだけで動作します。

プログラマーが呼び出し側のコードを変えることなく、プリセットを差し替えるだけでエフェクトを変更できるため、チーム内の役割分担がしやすく、後からの調整も容易です。

---

### Latent Action

TransitionFXでは一部のブループリントに **Latent Action** を採用しているため、コールバック関数やフラグ管理を自分で書く必要がありません。完了ピンが発火してから次の処理を繋ぐだけで処理の逐次実行が可能です。

`bHoldAtMax` と `ReleaseHold` を組み合わせると、「画面が完全に覆われた状態で一時停止 → バックグラウンドでレベルロード → 完了後に再開」というロード画面パターンも実現できます。

---

### GameInstance Subsystem

マネージャーは **GameInstance Subsystem** として動作するため、レベルをまたいでも状態が維持されます。フェードアウト→レベル遷移→フェードインという一連のシーケンスはプラグインが自動で管理します。入力ブロックやエフェクトのプール管理も自動で行われるため、既存のゲームに組み込んでも他のコードと干渉しにくい設計にしました。

## 主な機能
*   **UE 5.5+ Native:** 最新のUnreal Engine向けです。
*   **Procedural Rendering:** テクスチャレスなSDFベースのレンダリングにより、あらゆる解像度で劣化せず、アスペクト比の歪みを自動的に補正します。
*   **2 つの描画経路:** PostProcess（既定）に加え、UMG/Slate UI ごと覆えるフルスクリーンのウィジェットレイヤー版を用意。プリセットで切り替えるだけで Blueprint API は共通です。[ウィジェットレイヤー版](#ウィジェットレイヤー版)を参照。
*   **Design-First Workflow:**
    *   **Data Asset Driven:** トランジションパターン、持続時間、カーブを再利用可能な「プリセット」として管理します。
    *   **Auto Input Blocking:** トランジション中のプレイヤー入力ブロックを自動的に処理します。
    *   **Pause Support:** ゲームが一時停止中でもスムーズに動作します。
*   **Versatile Control:**
    *   **Forward / Reverse:** トランジションモードを使用して、単一のプリセットで「フェードアウト」と「フェードイン」を制御します。
    *   **Speed Control:** `SetPlaySpeed`による動的な再生速度調整が可能です。
*   **Audio Integration:** 効果音（SFX）をトランジションと同期させます。システムがオーディオのライフサイクルを管理し、開始時に再生し、トランジションがキャンセルされた場合は自動的に停止します。
*   **Event System:** `OnTransitionStarted`、`OnTransitionCompleted`、`OnTransitionHoldStarted`デリゲートを使用して、正確なゲームプレイロジックのタイミングを取得できます。進捗に応じた処理には `OnTransitionProgressChanged` と `OnProgressThresholdReached` も使えます。
*   **Blueprint Support:** クリーンで簡単なスクリプティングのためのLatent Actionノード（`PlayTransitionAndWait`）が含まれています。
*   **Sequence Playback:** `TransitionSequence` データアセットで複数のトランジションを連結できます。エントリごとの再生時間の上書き、ステップ間のディレイ、ループに対応しています。
*   **Level Transitions:** `Open Level With Transition` で、フェードアウト → レベルのオープン → 新しいレベルでのフェードインを自動で行います。
*   **Editor Preview Tool:** PIE なしでエディタ上で PostProcess 版トランジションをプレビューできます。再生・逆再生・ループ・速度変更・スクラブと、GIF キャプチャに対応しています。[Preview Tool Manual](docs/TransitionFX_PreviewTool_Manual.md)（英語）を参照。

## 動作環境・プラットフォームサポート

*   **エンジンバージョン:** Unreal Engine **5.5** 以降。それ以前のバージョン（5.3、5.4）は公式にはサポートされていません。
*   **プロジェクトタイプ:** **C++ プロジェクト・Blueprint-only プロジェクトの両方**で動作します。通常の使用に C++ は不要です。
*   **レンダリング:** PostProcess 版プリセット（`PostProcessTransitionEffect`）には PostProcess 対応のレンダリングパイプライン（Deferred、または PostProcess 有効の Forward）が必要です。ウィジェットレイヤー版プリセット（`WidgetTransitionEffect`）は Slate 経由で描画します。
*   **プラットフォーム:** Win64（DirectX 12 / SM6）と Linux（Vulkan）。`TransitionFX.uplugin` の `PlatformAllowList` で両モジュールとも Win64 と Linux を指定しているため、Mac・コンソール・モバイル向けにはビルドされません。Linux 対応は新しく、Win64 ほど検証されていません。ランタイムモジュールは Windows からクロスコンパイルした Linux 向けパッケージビルドで確認済みですが、Linux 版 Unreal Editor での動作は未検証です。SDF ベースのエフェクトは GPU 負荷が中心のため、低スペックな GPU ではパフォーマンスが変動する可能性があります。

## サンプルプロジェクト

すぐに試せるサンプルプロジェクトを [Releases ページ](https://github.com/EmbarrassingMoment/TransitionFX_Dev/releases) から入手できます。プラグインのソース一式と、次の 2 つのサンプルレベルが含まれています。

*   **`L_ShowCase`:** 58 種のプリセットを再生できます。37 種の組み込みエフェクトのうち 36 種（+ `DA_FadeToBlack`）と、ウィジェットレイヤー版（`DA_Widget_*`）プリセット 21 種です。詳しくは [ShowCase Level](docs/SHOWCASE_LEVEL.md) を参照してください。
*   **`L_WidgetLayerSample`:** 画面の半分を不透明な UMG パネルで覆い、ウィジェットレイヤー版プリセットと PostProcess 版を比較できます。詳しくは [Widget Layer Sample](docs/WIDGET_LAYER_SAMPLE.md) を参照してください。

▶ [YouTube でサンプル動画を見る](https://www.youtube.com/watch?v=L8d-S7VqaMs&feature=youtu.be)

**動作環境:** Unreal Engine 5.8、Windows、DX12 SM6、Visual Studio 2022（C++ によるゲーム開発ワークロード）

> **注意:** サンプルプロジェクトのビルドターゲットは UE 5.7 以降が必要な `BuildSettingsVersion.V7` を使用しているため、UE 5.8 向けに設定されています。プラグイン本体は UE 5.5 以降に対応しています。

1. Releases ページから `TransitionFX_SampleProject_vX.X.X.zip` をダウンロードします。
2. zip を任意のフォルダに展開します（スペースや非 ASCII 文字を含むパスは避けてください）。
3. `TransitionFX_Dev.uproject` を右クリックし、**「Visual Studio プロジェクトファイルを生成」** を選択します。
4. `TransitionFX_Dev.uproject` を開きます。モジュールの再ビルドを促すダイアログが表示されたら **Yes** をクリックしてください。
5. エディタは既定で `L_ShowCase` レベルを開きます。**Play** を押すとエフェクトをインタラクティブに確認できます（2 つの描画経路を比較するには `L_WidgetLayerSample` を開きます）。

> **注意:** 初回起動時はシェーダーコンパイルに数分かかる場合があります。

## インストール

### 方法 A: Fab からインストール（推奨）
1. [Fab](https://www.fab.com/listings/82f9a51f-52e6-4a01-a637-43a4dac76c0a) からプラグインを取得します。
2. Unreal Editor で **Window > Fab** を開きます。
3. ライブラリで `TransitionFX` を見つけ、**Add to Project** をクリックします。
4. エディタのプラグインウィンドウで `TransitionFX` を有効にします。

### 方法 B: 手動インストール
1. [Releases ページ](https://github.com/EmbarrassingMoment/TransitionFX_Dev/releases) から `TransitionFX_SampleProject_vX.X.X.zip` をダウンロードするか、このリポジトリをクローンします。
2. `Plugins/TransitionFX` フォルダをプロジェクトの `Plugins` ディレクトリにコピーします（`Plugins` が無い場合は作成してください）。
3. エディタのプラグインウィンドウで `TransitionFX` を有効にします。

> **注意:** Releases の ZIP にはプラグインがソースコードのみで含まれ、ビルド済みバイナリは含まれません。お使いのエンジン向けにコンパイルする必要があるため、Visual Studio 2022（C++ によるゲーム開発ワークロード）が必要です。ビルド済みのプラグインを使う場合は方法 A を利用してください。

![Plugins ウィンドウで TransitionFX を有効化](docs/images/install_enable_plugin.png)

## クイックスタート

### 1. プリセットの作成
コンテンツブラウザで右クリック > `Miscellaneous` (その他) > `Transition Preset` を選択し、名前を付けます（例：`DA_FadeBlack`）。
`Miscellaneous` > `Data Asset` を選び、クラス選択ダイアログで `Transition Preset` を選んで作成することもできます。

![Data Asset のクラス選択ダイアログで Transition Preset を選択](docs/images/quickstart_create_data_asset.png)

*   **Effect Class:** `PostProcessTransitionEffect`（新規プリセットの既定値）。UMG/Slate UI も覆いたい場合は `WidgetTransitionEffect` に変更します（[ウィジェットレイヤー版](#ウィジェットレイヤー版)を参照）。
*   **Transition Material:** `MI_Transition_Fade`（または`MI_Transition_Iris`、`MI_Transition_Diamond`など。同梱プリセットは `M_Transition_*` マスターのこれらのインスタンスを使用しています）を選択します。ウィジェットレイヤー版のプリセットでは対応する `MI_Widget_*` インスタンスを使用します。
*   **bOverrideTransitionColor / TransitionColor:** (任意) 有効にすると、呼び出しごとにパラメータオーバーライドを渡さなくても、このプリセット固有のトランジションカラー（白へのフェードなど）を設定できます。色はマテリアルの `FadeColor` パラメータに適用され、呼び出し側の `Override Params` で色を指定した場合はそちらが優先されます。
*   **Default Duration:** 秒単位で時間を設定します（例：`1.0`）。
*   **Easing Type / Progress Curve:** イージング関数を選択します（デフォルト：`Linear`）。`Progress Curve` スロットは `Easing Type` が `Custom Curve` のときだけ表示され、独自のフロートカーブを指定できます。[イージングとタイミング](#イージングとタイミング)を参照。
*   **bAutoBlockInput:** `True` にすると、トランジション中はプレイヤーの移動入力と視点入力を無視します（デフォルト：`True`）。HUD も非表示になります。UI ウィジェットのクリックはブロックされません。
*   **bTickWhenPaused:** `True` にすると、ゲームが一時停止中でもトランジションを再生します（デフォルト：`True`）。
*   **Priority:** PostProcess ボリュームの優先度です（デフォルト：`1000`）。`PostProcessTransitionEffect` でのみ使用され、ウィジェットレイヤー版プリセットでは代わりに `WidgetZOrder` を使用します。
*   **Widget ZOrder:** フルスクリーンオーバーレイの重ね順です（デフォルト：`10000`）。`WidgetTransitionEffect` でのみ使用されます。
*   **Audio:** (任意) 再生するサウンドアセットを割り当てます。ボリュームとピッチの制御が含まれます。

再生せずにプリセットを確認するには、右クリックして `Asset Actions` > `Validate Assets` を選びます（保存時にも実行されます）。Effect Class や Transition Material の未設定、`Progress` パラメータのないマテリアル、Effect Class とドメインが合わないマテリアル（`PostProcessTransitionEffect` には `MI_Transition_*`、`WidgetTransitionEffect` には `MI_Widget_*`）を報告します。

![TransitionPreset の設定パネル（プロパティ一覧）のスクリーンショット](docs/images/quickstart_preset_settings.png)

### 2. ブループリントから呼び出す
レベルブループリントまたはGameInstanceで`Play Transition And Wait`ノードを使用します。

![Play Transition And Wait ノード](docs/images/quickstart_bp_play_node.png)

*   **Fade Out (Forward):**
    `Play Transition And Wait` (Preset: `DA_FadeBlack`, Mode: `Forward`, Speed: `1.0`, Invert: `False`)
    *（完了後、画面は黒のままになります）*

*   **Fade In (Reverse):**
    `Play Transition And Wait` (Preset: `DA_FadeBlack`, Mode: `Reverse`, Speed: `1.0`, Invert: `False`)
    *（完了時にエフェクトは自動的に削除されます）*

*   **Random Play (ランダム再生):**
    `Play Random Transition And Wait` ノードを使用すると、プリセットの配列からランダムにトランジションを再生できます。

### 3. トランジション付きでレベルを切り替える
`Open Level With Transition` ノードを使うと、フェードアウト → レベルのオープン → 新しいレベルでのフェードインまでを自動で行います。Latent 版の `Open Level With Transition And Wait` ノードも同じ処理を行い、フェードアウトが完了して `OpenLevel` が呼ばれた直後に `Completed` が発火します。新しいレベルのロード完了は待ちません。

![Open Level With Transition And Wait ノード](docs/images/quickstart_open_level_bp.png)

*   **レベル遷移:**
    `Open Level With Transition And Wait` (Level Name: `MainLevel`, Preset: `DA_FadeBlack`, Duration: `1.0`)
    *（Duration はフェードアウトとフェードインの両方に適用されます）*

### 4. イベント
`TransitionManagerSubsystem`内の以下のイベントにバインドできます：
*   **OnTransitionStarted:** トランジション開始時に発火します。
*   **OnTransitionCompleted:** トランジション終了時に発火します。
*   **OnTransitionHoldStarted:** トランジションが最大進行度（1.0）でホールド（一時停止）されたときに発火します（`bHoldAtMax` が true の場合）。
*   **OnTransitionProgressChanged:** トランジション再生中、毎Tickイージング適用済みの進捗値（0.0〜1.0）をブロードキャストします。
*   **OnProgressThresholdReached:** `AddProgressThreshold` で登録した閾値を進捗が超えた際に1回だけ発火します。

> ロード画面パターン・デバッグ・イベント活用など詳細な手順については [クイックスタートガイド](docs/QUICKSTART_JP.md) を参照してください。

## ドキュメント

| ドキュメント | 内容 |
| :--- | :--- |
| [クイックスタートガイド](docs/QUICKSTART_JP.md)（[English](docs/QUICKSTART_EN.md)） | セットアップ手順、ロード画面パターン、デバッグ、イベントの活用 |
| [API リファレンス](docs/API_Reference_JP.md)（[English](docs/API_Reference_EN.md)） | Blueprint ノードと C++ 関数の詳細 |
| [FAQ](docs/FAQ_JP.md)（[English](docs/FAQ_EN.md)） | トラブルシューティングとよくある質問 |
| [Preview Tool Manual](docs/TransitionFX_PreviewTool_Manual.md) | エディタのプレビューツール、GIF キャプチャ、新しいトランジションマテリアルの追加方法（英語のみ） |
| [ShowCase Level](docs/SHOWCASE_LEVEL.md) | `L_ShowCase` サンプルレベルの操作方法と収録プリセット |
| [Widget Layer Sample](docs/WIDGET_LAYER_SAMPLE.md) | ウィジェットレイヤー版と PostProcess 版を比較する `L_WidgetLayerSample` レベル |
| [ロードマップ](docs/ROADMAP_JP.md)（[English](docs/ROADMAP_EN.md)） | 優先度別の予定機能と提供済みの項目 |
| [AIエージェントガイド](docs/AI_AGENT_GUIDE_JP.md)（[English](docs/AI_AGENT_GUIDE_EN.md)） | Claude Code、Codex、Cursor、Copilot などにプラグイン同梱の `AGENTS.md` を読ませる方法 |
| [CHANGELOG](CHANGELOG.md) | リリース履歴（英語のみ） |

## トランジションモード: Forward / Reverse / Invert

`Invert` フラグは画面のどの領域を覆うかを反転させます。これは再生方向を逆にする `Reverse` モードとは **別の設定** です。

> 以下の 2 つのプレビューは **Box** エフェクトで `Mode: Forward` に固定し、Invert フラグの違いのみを確認できるようにしています。

| Invert | 動作 | Preview |
| :--- | :--- | :--- |
| **Off**（デフォルト） | シーンが見えている状態から始まります。形が中央から広がり、画面を**覆います**。通常のフェードアウト。 | ![Forward Invert Off](docs/images/forward_invert_off.webp) |
| **On** | 画面が覆われた状態から始まります。同じ形の穴が中央から広がり、シーンが**見えるようになります**。 | ![Forward Invert On](docs/images/forward_invert_on.webp) |

`Mode` と `Invert` の組み合わせで、画面の覆い方が 2 通り、開き方が 2 通りになります：

| Mode | Invert | 開始 → 終了 | 見た目（中央から広がる形の場合） |
| :--- | :--- | :--- | :--- |
| Forward | Off | 見える → 覆う | 形が中央から広がり、画面を覆います。 |
| Reverse | Off | 覆う → 見える | 上の逆再生です。形が中央へ縮んでいきます。 |
| Forward | On | 覆う → 見える | その形の穴が中央から開きます。 |
| Reverse | On | 見える → 覆う | 穴が端から中央へ閉じます（昔ながらのアイリスアウト）。 |

> **Tip:** `Reverse` モードを使わずにフェードインを実現したい場合は `Mode: Forward` + `Invert: True` の組み合わせが使えます。`Open Level With Transition` のフェードインもこの組み合わせです。

## トランジションシーケンス

「フェード → アイリスオープン → ディゾルブイン」のような複合的な演出は、`TransitionSequence` データアセットで実現できます。

![シーケンスのサンプル: Fade (Forward) → Hexagon (Reverse)](docs/images/sequence_fade_hexagon.webp)

*同梱の `DA_SequenceSamples`: `DA_Fade` を Forward、続けて `DA_Hexagon` を Reverse で再生。`Play Sequence And Wait` 1 回の呼び出しで連続再生されます。*

### シーケンスの作成
1. Content Browser を右クリック > `Miscellaneous` > `Transition Sequence` を選択します。
2. `Entries` 配列にエントリを追加します。各エントリは以下を指定できます：
    - **Preset** — 再生するトランジションのプリセット
    - **Mode** — Forward / Reverse
    - **Duration Override** — 0 の場合はプリセットの DefaultDuration を使用
    - **Invert** — マスクを反転
    - **Delay After** — 次のエントリに進む前の待機秒数
    - **Override Params** — このエントリ専用のマテリアルパラメータオーバーライド
3. （任意）`bLoop` を有効にし、`LoopCount` で繰り返し回数を指定します。`bLoop = true` かつ `LoopCount = 0` は無限ループです。

### シーケンスの再生
`Play Sequence And Wait` Latent ノードを使用するか、サブシステムの `PlaySequence` を直接呼び出します。

### イベント
- **OnSequenceCompleted** — シーケンス全体（ループを含む）が完了した際に発火します。
- **OnSequenceStepChanged(int32 StepIndex)** — 新しいエントリに進むたびに発火します。

### 制約事項
- シーケンス内にレベル遷移は含められません。レベル遷移は `OpenLevelWithTransition` を単独で使用してください。
- 同時に再生できるシーケンスは 1 つだけ。新しいシーケンスを開始すると、直前のものは停止します。
- シーケンス再生中に `StartTransition` や `OpenLevelWithTransition` を呼び出すと、シーケンスはキャンセルされます。
- シーケンス内では `bHoldAtMax` を使えず、各エントリは最後まで再生されます。ロード画面には `bHoldAtMax` を指定した `StartTransition` を使用してください。
- レベル遷移の待機中は `PlaySequence` は無視されます。

## API リファレンス
以下の表は Blueprint から呼び出せる API の一覧です。ピンの詳細や C++ のシグネチャは [API リファレンス](docs/API_Reference_JP.md) を参照してください。

### Blueprint ノード

| ノード | 説明 |
| :--- | :--- |
| **Play Transition And Wait** | プリセットを再生し、完了後に `Completed` から処理を続けます。 |
| **Play Transition And Wait With Duration** | 上と同じですが、再生速度の代わりに秒数で再生時間を指定します。 |
| **Play Random Transition And Wait** | プリセットの配列からランダムに選んで再生します。 |
| **Play Sequence And Wait** | `TransitionSequence` をループも含めて最後まで再生してから続行します。 |
| **Open Level With Transition** | フェードアウト、レベルのオープン、新しいレベルでのフェードインを自動で行います。 |
| **Open Level With Transition And Wait** | 上の Latent 版です。フェードアウトが完了して `OpenLevel` が呼ばれた直後に `Completed` が発火します。 |
| **Quick Fade To Black / Quick Fade From Black** | 同梱の `DA_FadeToBlack` プリセットで黒フェードを行います。完了は待たず、プリセットの準備も不要です。 |
| **Is Any Transition Playing** | トランジションが再生中なら true を返します。 |
| **Apply Easing** | アルファ値に `ETransitionEasing` のカーブを適用する Pure な数学ノードです。 |

### サブシステム関数（`TransitionManagerSubsystem`）

| 関数 | 説明 |
| :--- | :--- |
| **StartTransition(Preset, Mode, PlaySpeed, bInvert, bHoldAtMax, OverrideParams)** | 完了を待たずにトランジションを開始します。`bHoldAtMax` を指定すると画面を覆った状態で保持でき、ロード中などに使えます。 |
| **ReleaseHold()** | 最大進行度で保持中のトランジションを完了させます。ホールドしていたフェードアウトは完了後も画面を覆い続けます。 |
| **StopTransition()** | 現在のトランジションを即座に停止します。完了したフェードアウトが画面を覆ったまま残っている場合は、そのエフェクトを取り除きます。再生中のシーケンスも停止します。 |
| **ReverseTransition(bool bAutoStop)** | 再生方向を反転します（例：フェードアウトからフェードインへ）。ホールド中や、完了したフェードアウトからも使えます。 |
| **InvertTransition(bool bAutoComplete)** | マスクを反転してトランジションを順方向に再生し直します。`bAutoComplete = false` の場合は最大進行度で保持します。 |
| **SetPlaySpeed(float PlaySpeed)** | 再生速度の乗数を動的に変更します。 |
| **ForceClear()** | トランジションの状態をすべてクリアし、プレイヤー入力を復帰させます。コンソールコマンド `TransitionFX.ForceClear` でも実行できます。 |
| **GetCurrentProgress()** | 現在の進捗状況（0.0〜1.0）をイージング適用前の値で返します。 |
| **IsTransitionPlaying()** | トランジションが再生中またはホールド中の場合に true を返します（完了後は、完了したフェードアウトが画面を覆ったまま残っていても false）。 |
| **IsCurrentTransitionFinished()** | トランジションが終了状態に達している場合に true を返します（ポーリングに便利です）。 |
| **AddProgressThreshold(float Threshold) / ClearProgressThresholds()** | `OnProgressThresholdReached` をトランジションごとに 1 回発火させる進捗値を登録・クリアします。登録した閾値はクリアするまで残り、新しいトランジションの開始時に再び発火できるようになります。 |
| **OpenLevelWithTransition / PrepareAutoReverseTransition** | レベル遷移用です。`PrepareAutoReverseTransition` は次のレベルロード時のフェードインを準備するだけで、トランジションは開始しません。 |
| **PlaySequence / StopSequence / IsSequencePlaying / GetCurrentSequenceStep** | シーケンス再生。[トランジションシーケンス](#トランジションシーケンス)を参照。 |
| **PreloadTransitionPresets / AsyncLoadTransitionPresets** | シェーダーのウォームアップ。[パフォーマンス最適化](#パフォーマンス最適化)を参照。 |

## 組み込みエフェクト

| Effect Name | Description | Preview |
| :--- | :--- | :--- |
| **Fade** | 標準的な不透明度のフェード。シンプルで軽量です。 | ![Fade](docs/images/effect_fade.webp) |
| **Iris** | 円が中央から広がって画面を覆うクラシックな円形ワイプ。アスペクト比補正済み。 | ![Iris](docs/images/effect_iris.webp) |
| **Flower Iris** | 丸い花びらを持つ花形のアイリスワイプ。花びらの数や形状（鋭さ）を調整可能。 | ![Flower Iris](docs/images/effect_flower_iris.webp) |
| **Heart Iris** | ハート形のアイリスが中央へ閉じ、途中で一度ドクンと脈打つトランジション。脈打つ強さを調整可能（0 で普通のアイリス）。 | ![Heart Iris](docs/images/effect_heart_iris.webp) |
| **Diamond** | ひし形が中央から広がって画面を覆うワイプ。レトロなスタイル。 | ![Diamond](docs/images/effect_diamond.webp) |
| **Diamond Band Wipe** | 中央からひし形が広がると同時に四隅からも閉じていき、間に残ったひし形の帯が細くなって画面を覆うトランジション。 | ![Diamond Band](docs/images/effect_diamond_wipe.webp) |
| **Box** | 中央から拡大するシンプルな正方形。基本的な幾何学的トランジション。 | ![Box](docs/images/effect_box.webp) |
| **Linear Wipe** | 方向性のあるワイプ（角度調整可能）。画面の端から端まで正確に覆います。 | ![Linear Wipe](docs/images/effect_linear_wipe.webp) |
| **Sliding Doors** | エレベーターやエアロックのドアのように、2枚のパネルが左右からスライドして中央で合流するワイプ。 | ![Sliding Doors](docs/images/effect_slidingdoor.webp) |
| **Corner Wipe** | 指定した画面の角（四隅）を基準点とし、対角線に向かって領域が斜めに拡大していくワイプ。開始する角はパラメータ(0〜3)で自由に選択可能。 | ![Corner Wipe](docs/images/effect_cornerwipe.webp) |
| **Split** | 画面中央を通る線から帯が両側へ広がって画面を覆うワイプ。線の角度（水平、垂直、斜めなど）を自由に調整可能です。 | ![Split](docs/images/effect_split.webp) |
| **Wavy Curtain** | Linear Wipeに似ていますが、カーテンのような波打つ境界線を持つ方向性ワイプです。 | ![Wavy Curtain](docs/images/effect_wavy_curtain.webp) |
| **Radial Wipe** | 時計のような放射状ワイプ。滑らかなエッジと開始角度の調整をサポート。 | ![Radial Wipe](docs/images/effect_radial_wipe.webp) |
| **Fan** | 中央から扇状のブレードが放射状に広がり、回転しながら画面を覆っていく風車（扇）のようなワイプ。 | ![Fan](docs/images/effect_fan.webp) |
| **Ripple Rings** | 同心円のリングが中央から順に現れ、太くなりながらつながって画面を覆うトランジション。リングの数、リング間の遅延、エッジの柔らかさを調整可能。 | ![Ripple Rings](docs/images/effect_ripple_rings.webp) |
| **Orbit Rings** | 同心円のリングが1本ずつ時計のようなスイープで埋まっていくトランジション。隣り合うリングは逆方向に回り、開始角度もリングごとに異なります。リングの数、リング間の遅延、リング同士の隙間を調整可能。 | ![Orbit Rings](docs/images/effect_orbit_rings.webp) |
| **Tiles** | 画面がグリッド状に分割され、四角いブロックが右上から左下へ斜めの波のように広がります。 | ![Tiles](docs/images/effect_tiles.webp) |
| **Spiral Tiles** | 左上と右下の角から2本のアームが渦巻き（矩形スパイラル）の順にタイルを1枚ずつ出しながら中央へ進み、画面の真ん中で閉じるトランジション。列数・行数、アームの本数（1 または 2）、同時に成長するタイルの数を調整可能。 | ![Spiral Tiles](docs/images/effect_spiral_tiles.webp) |
| **Box Roll** | 画面右から箱が転がり込み、下の段から順に積み上がって画面を覆うトランジション。段数、転がる速度、列・段ごとの遅延を調整可能。 | ![Box Roll](docs/images/effect_boxroll.webp) |
| **Equalizer** | LED イコライザーのバーがそれぞれのリズムで跳ねながら全体のレベルが上がり、最後にすき間が閉じて画面を覆うトランジション。バー数・セグメント数、テンポ、跳ねる大きさ、すき間を調整可能。 | ![Equalizer](docs/images/effect_equalizer.webp) |
| **Polka Dots** | 拡大する円（ハーフトーンパターン）の波が画面を覆います。ポップでモダンな外観。 | ![Polka Dots](docs/images/effect_polka_dots.webp) |
| **Blinds** | スタイリッシュなストライプ/ベネチアンブラインド効果。ストライプが拡大・結合して画面を覆います。 | ![Blinds](docs/images/effect_blinds.webp) |
| **Slice** | 短冊（ストリップ）が上と下から交互に、少しずつタイミングをずらしてスライドしてきて画面を覆うトランジション。分割数、エッジの柔らかさ、タイミングのずれを調整可能。 | ![Slice](docs/images/effect_slice.webp) |
| **Stripe Cascade** | 画面がストライプ状に分割され、1本ずつ遅延を伴って順番にワイプが流れていくトランジション。分割数、方向（4方向）、ストライプ間の遅延、エッジの柔らかさを調整可能。 | ![Stripe Cascade](docs/images/effect_stripe_cascade.webp) |
| **Chevron** | 「>」形の矢印の帯が連なって画面を横切り、各帯が後ろ側から塗られていくトランジション。帯の幅、矢印の傾き、ずれ、方向（Angle）を調整可能。 | ![Chevron](docs/images/effect_chevron.webp) |
| **Spiral** | 回転するスパイラルが中央から広がって画面を覆います。回転スピンと開始角度を調整可能。 | ![Spiral](docs/images/effect_spiral.webp) |
| **Random Tiles** | プロシージャルノイズを使用して、グリッドタイルがランダムな順序で現れる確率的なトランジション。 | ![Random Tiles](docs/images/effect_random_tiles.webp) |
| **Dissolve** | プロシージャルノイズを使用し、画面が霧や砂のように溶けていく王道のトランジション。最小限のマージン設定によりリニアなアニメーションを実現。 | ![Dissolve](docs/images/effect_dissolve.webp) |
| **Wind** | ストリークノイズを伴う方向性ワイプで、風が画像を吹き飛ばすような表現。 | ![Wind](docs/images/effect_wind.webp) |
| **Cross Wipe** | 十字の形が中央から拡大し、画像を四隅に押しやって消滅させます。 | ![Cross Wipe](docs/images/effect_cross_wipe.webp) |
| **Texture Mask** | グレースケールテクスチャを使用してトランジションの順序を決定します（黒=開始、白=終了）。パラメータオーバーライドによるカスタムマスクテクスチャをサポート。 | ![Texture Mask](docs/images/effect_texture_mask.webp) |
| **TV Switch Off** | ブラウン管テレビの電源を切った時のように、画面が上下に潰れて横線になり、最後に中央の点に向かって消滅するレトロなエフェクトです。 | ![TV Switch Off](docs/images/effect_tv_switch_off.webp) |
| **Hexagon** | SFテイストのハニカム（六角形）ワイプです。画面中央から波紋のように、各セルが滑らかに縮小して消滅します。 | ![Hexagon](docs/images/effect_hexagon.webp) |
| **Triangle** | 鋭利な三角形（ポリゴン）が画面中央から波紋のように大きくなり、つながって画面を覆うスタイリッシュなワイプ。 | ![Triangle](docs/images/effect_triangle.webp) |
| **Checkerboard** | 画面をチェッカーボード（市松模様）パターンで分割し、各タイルが拡大して画面を覆います。クラシックなレトロ風。 | ![Checkerboard](docs/images/effect_checkerboard.webp) |
| **Pixelate** | 画面の解像度を徐々に下げていくピクセル化エフェクト。フェードアウトまでモザイクが進行します。 | — |
| **Swirl** | 画面がねじれながら渦へ吸い込まれ、中央に暗い穴が広がるトランジション。ねじれ、ズーム（Dive）、穴の大きさ、フェードの開始を調整可能。シーンを歪める効果のため PostProcess 専用。 | ![Swirl](docs/images/effect_swirl.webp) |

> **Texture Mask（テクスチャマスク）のヒント:**
> マスクテクスチャをインポートする際は、正確な値を読み取るために **sRGB** のチェックを外し（sRGBオフ）、Compression Settings（圧縮設定）を **Masks (no sRGB)** または **Grayscale** に設定してください。

### ウィジェットレイヤー版

PostProcess 経路ではビューポートの上に描画される UMG/Slate ウィジェットを覆えません。利用頻度の高いエフェクトには**ウィジェットレイヤー版**を同梱しています。同じ SDF マテリアルをフルスクリーンの Slate オーバーレイ（`WidgetTransitionEffect`）に描画するため、UI ごとトランジションで覆えます。`DA_*` の代わりに `DA_Widget_*` プリセットを選ぶだけで、Blueprint API は共通です。

| エフェクト | ウィジェットレイヤー版プリセット | マテリアルインスタンス |
| :--- | :--- | :--- |
| Fade | `DA_Widget_Fade`、`DA_Widget_FadeToBlack` | `MI_Widget_Fade` |
| Iris | `DA_Widget_Iris` | `MI_Widget_Iris` |
| Linear Wipe | `DA_Widget_LinearWipe` | `MI_Widget_LinearWipe` |
| Dissolve | `DA_Widget_Dissolve` | `MI_Widget_Dissolve` |
| Radial Wipe | `DA_Widget_RadialWipe` | `MI_Widget_RadialWipe` |
| Checkerboard | `DA_Widget_CheckerBoard` | `MI_Widget_Checkerboard` |
| Blinds | `DA_Widget_Blinds` | `MI_Widget_Blinds` |
| Texture Mask | `DA_Widget_TextureMask` | `MI_Widget_TextureMask` |
| Diamond | `DA_Widget_Diamond` | `MI_Widget_Diamond` |
| Sliding Doors | `DA_Widget_SlidingDoor` | `MI_Widget_SlidingDoor` |
| Corner Wipe | `DA_Widget_CornerWipe` | `MI_Widget_CornerWipe` |
| Polka Dots | `DA_Widget_PolkaDots` | `MI_Widget_PolkaDots` |
| Random Tiles | `DA_Widget_RandomTiles` | `MI_Widget_RandomTiles` |
| Hexagon | `DA_Widget_Hexagon` | `MI_Widget_Hexagon` |
| Box | `DA_Widget_Box` | `MI_Widget_Box` |
| Split | `DA_Widget_Split` | `MI_Widget_Split` |
| Fan | `DA_Widget_Fan` | `MI_Widget_Fan` |
| Tiles | `DA_Widget_Tiles` | `MI_Widget_Tiles` |
| Cross Wipe | `DA_Widget_CrossWipe` | `MI_Widget_CrossWipe` |
| TV Switch Off | `DA_Widget_TVSwitchOff` | `MI_Widget_TVSwitchOff` |

*   **Widget ZOrder:** プリセットの `WidgetZOrder`（既定 `10000`）で重ね順を指定できます。自作ウィジェットがこれより大きい Z-order を使う場合は値を上げてください。
*   **ウィジェットレイヤーで利用できないエフェクト:** **Pixelate**、**Swirl**、**Slice**。Pixelate と Swirl はシーンを再サンプリングするため、オーバーレイでは再現できません。Slice のマテリアルは他のエフェクトとシーンの合成順が逆で、ウィジェットレイヤーへの変換が対応していません。それ以外のエフェクトのウィジェットレイヤー版は今後のリリースで追加予定です。
*   **Transition Preview Panel では表示されません:** エディタのプレビューツールは PostProcess ボリューム経由で描画し、`MI_Transition_*` のみを一覧するため、`MI_Widget_*` はプレビューできません。ウィジェットレイヤー版プリセットの確認は PIE（`L_ShowCase` または `L_WidgetLayerSample`）で行ってください。
*   ウィジェットレイヤー版のマテリアルは `Materials/Widget/` にあり、SDF ロジックと `Progress` / `Invert` / `FadeColor` パラメータは PostProcess 版と共通です。
*   **違いを確認する:** サンプルプロジェクトの `L_WidgetLayerSample` レベルは画面右半分に不透明な UMG パネルを置き、各 `DA_Widget_*` プリセットと PostProcess 版を並べて再生できます。詳しくは [Widget Layer Sample](docs/WIDGET_LAYER_SAMPLE.md) を参照してください。

| PostProcess 版（`DA_Iris`）— UMG パネルは見えたまま | ウィジェットレイヤー版（`DA_Widget_Iris`）— UMG パネルごと覆われる |
| :--- | :--- |
| ![PostProcess Iris over UMG](docs/images/widget_layer_postprocess_iris.webp) | ![Widget-layer Iris over UMG](docs/images/widget_layer_widget_iris.webp) |

## イージングとタイミング
Transition Presetの`Easing Type`（`EasingType`）プロパティを使用して、トランジションが時間とともにどのように進行するかを制御します。下表の名前はエディタ上の表示名で、括弧内は C++ の列挙値です。

> 以下のプレビューはすべて **Iris** エフェクトを使用して、イージングの違いを分かりやすく表示しています。

| Easing Type | Description | Preview |
| :--- | :--- | :--- |
| **Linear** | 一定速度（デフォルト）。単純なフェードに適しています。 | ![Linear](docs/images/easing_linear.webp) |
| **Sine In** (`EaseInSine`) | ゆっくり開始し、滑らかに加速します。 | ![EaseInSine](docs/images/easing_ease_in_sine.webp) |
| **Sine Out** (`EaseOutSine`) | 速く開始し、滑らかに減速します。 | ![EaseOutSine](docs/images/easing_ease_out_sine.webp) |
| **Sine In/Out** (`EaseInOutSine`) | 開始と終了で滑らかに加減速します。 | ![EaseInOutSine](docs/images/easing_ease_in_out_sine.webp) |
| **Cubic In** (`EaseInCubic`) | ゆっくり開始し、強く加速します。 | ![EaseInCubic](docs/images/easing_ease_in_cubic.webp) |
| **Cubic Out** (`EaseOutCubic`) | 速く開始し、強く減速します。 | ![EaseOutCubic](docs/images/easing_ease_out_cubic.webp) |
| **Cubic In/Out** (`EaseInOutCubic`) | 両端で顕著なイージング。 | ![EaseInOutCubic](docs/images/easing_ease_in_out_cubic.webp) |
| **Expo In** (`EaseInExpo`) | ほぼ静止から開始し、指数的に加速します。 | ![EaseInExpo](docs/images/easing_ease_in_expo.webp) |
| **Expo Out** (`EaseOutExpo`) | 速く開始し、指数的に減速します。 | ![EaseOutExpo](docs/images/easing_ease_out_expo.webp) |
| **Expo In/Out** (`EaseInOutExpo`) | 両端でドラマチックなイージング。 | ![EaseInOutExpo](docs/images/easing_ease_in_out_expo.webp) |
| **Elastic Out** (`EaseOutElastic`) | トランジション終了時にエラスティック（弾性）オーバーシュート。 | ![EaseOutElastic](docs/images/easing_ease_out_elastic.webp) |
| **Bounce Out** (`EaseOutBounce`) | トランジション終了時にバウンス効果。 | ![EaseOutBounce](docs/images/easing_ease_out_bounce.webp) |
| **Custom Curve** (`Custom`) | `Progress Curve` に指定した独自のフロートカーブアセットを使用します。 | — |

*注: `Progress Curve` スロットは、`Custom Curve` が選択された場合にのみ表示されます。*

これらのカーブの視覚化については、[easings.net](https://easings.net/) を参照してください。

## パフォーマンス最適化

### シェーダーのプリロード（ヒッチング回避）
トランジションが初めて再生される際のフレームドロップ（ヒッチング）を防ぐために、Preload APIを使用してシェーダーを事前コンパイルする機能を用意しました。

**問題:** Unreal Engineはシェーダーをオンデマンドでコンパイルするため、トランジションエフェクトが初めて再生される際にわずかなスタッター（ヒッチング）が発生することがあります。
**解決策:** `PreloadTransitionPresets` 関数を利用してください。一時的な動的マテリアルインスタンスを作成し、ゲームプレイが開始する *前* にエンジンにシェーダーを準備させることができます。

**使用方法:**
**GameInstance Init** や **Level BeginPlay** などの安全な場所で `PreloadTransitionPresets` を呼び出します。
この関数に、最も頻繁に使用するトランジションプリセットの配列を渡します。

![Preload Transition Presets Blueprint](docs/images/performance_preload_bp.png)

```cpp
// C++ Example
TArray<UTransitionPreset*> MyPresets = { FadePreset, WipePreset };
TransitionSubsystem->PreloadTransitionPresets(MyPresets);
```
*マテリアルごとに一時的な動的マテリアルインスタンスを 1 つ作成し、保持せずにすぐ破棄します。*

**API リファレンス:**
*   **関数:** `TransitionManagerSubsystem->PreloadTransitionPresets(TArray<UTransitionPreset*> Presets)`

### 非同期ロード（ソフト参照）
メモリを節約するためにトランジションアセットを非同期（例：ロード画面中）でロードしたい場合は、Async APIを使用します。
バックグラウンドでアセットをロードし、自動的にシェーダーのウォームアップを実行し、最後にコールバックイベントを発火させます。

**使用方法:**
1. **ソフトオブジェクト参照 (Soft Object References)** の配列を `AsyncLoadTransitionPresets` に渡します。
2. システムはバックグラウンドでそれらをロードし、シェーダーをウォームアップします。
3. 準備が整うと `OnComplete` イベントが発火します。

ロードしたプリセットを TransitionFX がメモリに保持し続けることはありません。再生する予定のものは、`OnComplete` イベントで GameInstance の変数に入れるなどしてハード参照を持ってください。参照がないと、遅くともレベルが切り替わるときにガベージコレクションで再びアンロードされます。

**ブループリントでの使用:**
ソフトオブジェクト参照の配列を渡します。ロジック（例：レベルを開く）を「On Complete」デリゲートピンに接続します。

`FTransitionPreloadCompleteDelegate` はダイナミックデリゲートのため、`BindDynamic` で `UFUNCTION` にバインドしてください（ダイナミックデリゲートでは `CreateLambda` は使えません）。

```cpp
// C++ Example
// クラス宣言側:
//   UFUNCTION() void HandleTransitionsReady();

TArray<TSoftObjectPtr<UTransitionPreset>> SoftPresets = { ... };

FTransitionPreloadCompleteDelegate OnComplete;
OnComplete.BindDynamic(this, &UMyGameInstance::HandleTransitionsReady);
TransitionSubsystem->AsyncLoadTransitionPresets(SoftPresets, OnComplete);
```

**API リファレンス:**
*   **関数:** `AsyncLoadTransitionPresets(TArray<TSoftObjectPtr<UTransitionPreset>> Presets, FTransitionPreloadCompleteDelegate OnComplete)`

## プロジェクト設定

プラグイン全体のオプションは **編集 > プロジェクト設定 > プラグイン > TransitionFX**（`UTransitionFXSettings`）から変更できます。設定値は `Config/DefaultGame.ini` に保存されるため、ini ファイルを直接編集することも可能です:

```ini
[/Script/TransitionFX.TransitionFXSettings]
MaxPoolSizePerEffectClass=3
```

| 設定 | デフォルト | 説明 |
| :--- | :--- | :--- |
| **Max Pool Size Per Effect Class** | `3` | エフェクトクラスごとにプールへ保持するインスタンスの最大数。値を大きくすると異なるエフェクトを頻繁に切り替える際のアロケーションが減り、小さくするとアイドル状態のインスタンスが保持するメモリを削減できます。`0` に設定するとプーリングが完全に無効になります（使用済みインスタンスは GC に委ねられます）。 |

## 制約事項・注意点

*   **同時再生は 1 つのみ:** トランジションは一度に 1 つだけ再生できます。新しいトランジションを開始すると、現在アクティブなトランジションが置き換えられます。
*   **PostProcess ベースの描画（既定の経路）:** `PostProcessTransitionEffect` はトランジションを PostProcess エフェクトとして描画します。これにより：
    *   エフェクトは描画されたシーンを覆います。キャンバスの HUD（`AHUD`）、`stat` 表示、画面上のデバッグメッセージはその後に描画されるため、見えたままになります。`bAutoBlockInput` が有効なら HUD はトランジション中に非表示になります。
    *   UMG/Slate ウィジェットはトランジションで**覆われません**。
    *   UI ごと覆う必要がある場合は `DA_Widget_*` プリセット（`WidgetTransitionEffect`）を使うか、`OnTransitionStarted` デリゲートでウィジェットの Visibility を手動で設定してください。[ウィジェットレイヤー版](#ウィジェットレイヤー版)を参照。
*   **マルチプレイヤー:** TransitionFX は**各クライアントでローカルに動作**します。サブシステムは GameInstance ごとに実行されるため、本質的にクライアントサイドの処理です。レプリケーションやサーバーサイドのトランジション制御は組み込まれていません。
*   **パッケージング:** プラグインウィンドウで有効になっていれば、Win64 と Linux のパッケージビルドに自動的に含まれます。プラグイン参照を手動で管理している場合は、`.uproject` ファイルの `Plugins` セクションに `TransitionFX` が含まれていることを確認してください。

## ロードマップ

予定している機能と優先度、提供済みの項目は [ロードマップ](docs/ROADMAP_JP.md) にまとめています。現在の優先度 High の項目は次のとおりです。

*   **残りのエフェクトのウィジェットレイヤー版**（Pixelate、Swirl、Slice を除く）
*   **マテリアルパラメータリファレンス**

コミュニティのフィードバックに応じて優先度は変更される場合があります。機能要望は [GitHub Issues](https://github.com/EmbarrassingMoment/TransitionFX_Dev/issues/new/choose) で受け付けています。

## カスタムエフェクト

TransitionFX では、`ITransitionEffect` インターフェースを実装することで独自のカスタムトランジションエフェクトを作成できます。

1. `UObject` を継承し `ITransitionEffect` を実装する新しい C++ クラスを作成します。
2. 必須メソッド `Initialize`、`UpdateProgress`、`Cleanup`、`SetInvert`、`SetParameters` を実装します。
3. `TransitionPreset` で `Effect Class` をカスタムクラスに設定し、カスタムマテリアルを割り当てます。

リファレンス実装については [`ITransitionEffect.h`](Plugins/TransitionFX/Source/TransitionFX/Public/ITransitionEffect.h) と [`PostProcessTransitionEffect`](Plugins/TransitionFX/Source/TransitionFX/Public/PostProcessTransitionEffect.h) を参照してください。

## FAQ

### Q: TransitionFX は UEFN（Unreal Editor for Fortnite）で動作しますか？

いいえ。TransitionFX は UEFN が制限しているランタイム機能に依存しています。具体的には、`SpawnActor` による PostProcessVolume の動的スポーン、`UMaterialInstanceDynamic` の生成とパラメータ操作、GameInstance サブシステム、および C++ プラグインのロードが挙げられます。これらはアーキテクチャ上の根本的な依存関係であり、軽微な非互換性ではないため、ビルドフラグや条件付きコンパイルで解決できるものではありません。Epic Games が将来的に UEFN のランタイム機能を拡張した場合には、サポートの可能性を改めて検討します。

よくある質問とトラブルシューティングについては [FAQ](docs/FAQ_JP.md) を参照してください。

## サポート・コントリビュート

*   **バグ報告・機能要望:** [GitHub Issues](https://github.com/EmbarrassingMoment/TransitionFX_Dev/issues/new/choose) で **Bug Report** または **Feature Request** テンプレートを使って Issue を作成してください。
*   **プルリクエスト:** 現在は受け付けていません。代わりに Issue を作成してください。報告に含める内容は [CONTRIBUTING.md](CONTRIBUTING.md)（英語）を参照してください。

## ライセンス
MIT License
