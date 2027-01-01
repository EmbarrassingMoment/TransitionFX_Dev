# TransitionFX FAQ（よくある質問）

TransitionFX プラグインに関するよくある質問をまとめています。

---

## 目次

- [トラブルシューティング](#トラブルシューティング)
- [仕様・挙動について](#仕様挙動について)
- [応用・ベストプラクティス](#応用ベストプラクティス)

---

## トラブルシューティング

### Q: トランジションがまったく表示されません。原因は何ですか？

以下を順番に確認してください。2〜4 は再生せずに確認できます（プリセットを右クリックして `Asset Actions` > `Validate Assets`）。

1. **プリセットが設定されていない:** ノードの `Preset` ピンが接続されているか確認してください。`nullptr` が渡された場合、エラーがログに出力され、内部で `ForceClear` が呼ばれます。
2. **マテリアルが未設定:** `TransitionPreset` データアセットを開き、`Transition Material` が設定されていることを確認してください。マテリアルが設定されていない場合、トランジションは描画されません。
3. **マテリアルに `Progress` パラメータがない:** すべてのトランジションマテリアルには `Progress` というスカラーパラメータが必要です。存在しない場合、エフェクトはアニメーションしません（エラーがログに出力されます）。
4. **Effect Class が未設定:** `Effect Class` が `PostProcessTransitionEffect` または `WidgetTransitionEffect`（またはカスタムエフェクトクラス）に設定されていることを確認してください。新規プリセットは `PostProcessTransitionEffect` が設定された状態で作成されるため、未設定になるのは値を消した場合だけです。未設定の場合、遷移は開始されず、プリセット名を含むエラーがログ出力されます。`WidgetTransitionEffect` には UI ドメインのマテリアル（`MI_Widget_*`）が必要で、PostProcess 用マテリアルはウィジェットレイヤーでは描画されません。
5. **PostProcess 設定の競合:** プロジェクトで既に極端な設定の Post Process Volume を使用している場合、視覚的に干渉する可能性があります。プリセットの `Priority` 値（デフォルト: 1000）が、自分で置いたボリュームの優先度より大きいことを確認してください。

### Q: ゲームをポーズするとトランジションが止まります。

`TransitionPreset` の `bTickWhenPaused` を確認してください。デフォルトは `true` です。`false` の場合、ゲームのポーズ中はトランジションが止まり、ポーズを解除すると続きから再生されます。

トランジションは再生されるのに `Play Transition And Wait` の先のノードが実行されない場合は、そのノードがアクターまたはレベルブループリントにあります。ゲームのポーズ中、Unreal はアクターの Latent ノードを更新しないため、`Completed` はポーズを解除してから発火します。ウィジェットブループリントのノードはポーズ中でも完了します。アクターでは、ポーズ中でも発火する `OnTransitionCompleted` にバインドするか、`Tick Even when Paused` を有効にしてください。後者の場合、アクターのブループリントには有効な `Event Tick` も必要です。新規ブループリントに最初からあるグレーアウトした `Event Tick` は、何かを接続するまで無効です。

### Q: トランジションが UMG ウィジェット / HUD の後ろで再生されます。

既定の `PostProcessTransitionEffect` ではそれが正常な挙動です。PostProcess は Slate より前に処理されるため、ビューポートの上に描画される UI は覆われません。ウィジェットレイヤー版プリセット（`DA_Widget_*`。20 エフェクトで利用可能で、一覧は README の [ウィジェットレイヤー版](../README.ja.md#ウィジェットレイヤー版) を参照）を使ってください。これらは `WidgetTransitionEffect` で同じマテリアルを UI の上のフルスクリーンオーバーレイに描画します。それでも自作ウィジェットが手前に出る場合は、プリセットの `WidgetZOrder`（既定 `10000`）を上げてください。ウィジェットレイヤー版がないエフェクト（シーンを再サンプリングする Pixelate・Swirl や、Slice など）は UI を覆えないため、その場合は `OnTransitionStarted` で UI を非表示にしてください。

### Q: ウィジェットレイヤー版マテリアル（`MI_Widget_*`）が Transition Preview Panel に表示されません。

既知の制限です。エディタのプレビューツールは PostProcess ボリューム経由でマテリアルを描画し、`Materials/Instances/` にある PostProcess ドメインのインスタンスだけを一覧するため、UI ドメインの `MI_Widget_*` はプレビューできません。ウィジェットレイヤー版プリセットの確認は PIE で行ってください。`L_ShowCase` サンプルレベルにはすべての `DA_Widget_*` プリセットが登録されており、`L_WidgetLayerSample` では PostProcess 版との覆い方の違いを並べて確認できます。

### Q: マテリアルインスタンスが見つからないというエラーが出ます。

以下の原因が考えられます：
- プリセットが参照しているマテリアルアセットがコンテンツブラウザで**移動またはリネーム**された。プリセット内のマテリアルを再設定してください。
- プラグインのコンテンツが正しくコピーされていない。`Plugins/TransitionFX/Content/Materials/` ディレクトリが存在し、`M_Transition_*.uasset` ファイルが含まれていることを確認してください。
- `TextureMask` エフェクトを使用している場合、マスクテクスチャの **sRGB がオフ**になっており、圧縮設定が **Masks (no sRGB)** または **Grayscale** になっていることを確認してください。

### Q: アセットピッカーに同梱プリセット（`DA_*`）が表示されません。

TransitionFX 自身のピッカーは常にプラグインのコンテンツを表示します。対象は Blueprint ノードの `TransitionPreset` / `TransitionSequence` 型のピン（*Play Transition And Wait* の **Preset** など）、Transition Sequence の各エントリの **Preset**、プリセットの **Transition Material** です。それ以外のピッカー（自分で追加した `TransitionPreset` 型の Blueprint 変数やプロパティなど）はエディタの **Show Plugin Content** 設定に従い、この設定は UE 5.8 より前では既定でオフです。コンテンツブラウザの **Settings** メニューからオンにするか、自作の C++ プロパティに `meta = (ForceShowPluginContent)` を付けてください。

---

## 仕様・挙動について

### Q: トランジション中の入力自動ブロックはどのように動作しますか？

プリセットの `bAutoBlockInput` が `true`（デフォルト）の場合、サブシステムはトランジション開始時に、最初のローカルプレイヤーのコントローラーが移動入力と視点入力を無視するようにし（`SetIgnoreMoveInput` / `SetIgnoreLookInput`）、プレイヤーの HUD（`AHUD`）と仮想ジョイスティックを非表示にします。どちらもエフェクトが画面から消えたときに元へ戻ります。完了したフェードアウトが画面を覆っている間は、入力もブロックされたままです。
- 追加の Blueprint ロジックは不要です。`StopTransition` や `ForceClear` でも入力はアンブロックされます。
- 無視されるのは移動入力と視点入力だけです。ジャンプや攻撃などのアクション、UI ウィジェットのクリックといったほかの入力は届き、マウスカーソルの表示も変わりません。これらも止めたい場合は、`OnTransitionStarted` でボタンを無効にするか、`Disable Input` を呼んでください。
- プレイヤーのポーンは表示されたままで、UMG ウィジェットも非表示になりません。
- カットシーンなどでゲーム側がブロックした入力は、トランジションの後もブロックされたままです。トランジションの開始時にすでに非表示だった HUD も、非表示のままです。トランジションの再生中や画面を覆っている間に HUD を非表示にした場合は、フェードインの終了時に再び表示されます。フェードインの `Completed` ピンの後で非表示にするか（`OnTransitionCompleted` では早すぎます）、両方のフェードのプリセットで `bAutoBlockInput` をオフにしてください。

### Q: ServerTravel / シームレストラベルでも使えますか？

TransitionFX は **GameInstance Subsystem** として動作するため、サブシステム自体は `ServerTravel` を含むレベル遷移後も生存します。`OpenLevelWithTransition` は常に `Open Level` を呼ぶため、`ServerTravel` では各クライアントで次の 2 つを組み合わせてください。

1. フェードアウトを再生します。
2. トラベルが始まる前に `PrepareAutoReverseTransition(Preset, Duration)` を呼びます。次のレベルがロードされるとすぐにフェードインが再生されます。

フェードインは `PostLoadMapWithWorld` で始まり、エンジンはシームレストラベルの終了時にもこれを発火します。シームレストラベルでは、2 つのフェードの間にトランジションマップが見えます。マルチプレイヤーのセッションでの動作は未検証です。

### Q: オブジェクトプーリングの仕組みはどうなっていますか？

サブシステムは内部的にトランジションエフェクトインスタンスのプール（`TMap<UClass*, FTransitionEffectPool>`）を維持しています。トランジション終了時、エフェクトオブジェクトは破棄される代わりにプールに返却されます。次に同じエフェクトクラスが要求された際に、プールされたインスタンスが再利用されます。

- **プール上限:** デフォルトではエフェクトクラスごとに最大 **3 インスタンス**。**プロジェクト設定 > プラグイン > TransitionFX > `MaxPoolSizePerEffectClass`** で変更可能（0 に設定するとプーリング無効）
- **超過分の処理:** 上限を超えたインスタンスは参照が解除され、Unreal の GC によって回収されます
- **ユーザーによる設定は不要** — プーリングはデフォルト設定のまま完全に自動で動作します

### Q: 再生中に音量やピッチを動的に変更できますか？

いいえ。`TransitionPreset` の `SoundVolume` と `SoundPitch` はサウンドの再生開始時に適用されます。トランジション再生中にこれらを変更する API はありません。動的なオーディオ制御が必要な場合は、`OnTransitionStarted` デリゲートを使用して独自のオーディオロジックをトリガーし、サウンドを別途管理してください。

### Q: なぜ PlayerController コンポーネントではなく GameInstance Subsystem を使っているのですか？

GameInstance Subsystem はレベル遷移をまたいで永続化されます。典型的なトランジションシーケンス — フェードアウト → レベルオープン → フェードイン — は 2 つの異なるレベルにまたがります。PlayerController コンポーネントは旧レベルのアンロード時に破棄され、トランジション状態が失われてしまいます。GameInstance Subsystem は、保留中のプリセットや自動リバースフラグなどのすべての状態をレベル境界をまたいでシームレスに維持します。

### Q: TransitionFX が依存するモジュールは何ですか？

ランタイムモジュール（`TransitionFX`）の依存先：
- `Core`、`CoreUObject`、`Engine` — 標準エンジンモジュール
- `Slate`、`SlateCore` — UI フレームワーク（ウィジェットレイヤーのオーバーレイに使用）
- `DeveloperSettings` — プロジェクト設定

エディタモジュール（`TransitionFXEditor`）は追加で `UnrealEd` および関連エディタモジュールに依存します。

サードパーティの依存関係はありません。

### Q: Latent Action パターンとは何ですか？

Latent Action は UE の Blueprint 機能で、非同期操作が完了するまでノードの**実行を一時停止**できるものです。TransitionFX では `Play Transition And Wait` が Latent Action として実装されており、トランジションを開始して完了まで実行ピンを保持し、完了後に `Completed` ピンを発火します。基本的な使用においては、手動でのタイマーチェック、ポーリング、コールバックバインドが不要になります。

### Q: 商用プロジェクトで TransitionFX を使用できますか？

はい。TransitionFX は **MIT ライセンス**の下で公開されており、ライセンス表示を含めることを条件に、商用利用、改変、再配布が制限なく許可されています。詳細はリポジトリルートの `LICENSE` ファイルを参照してください。

### Q: TransitionFX は UEFN（Unreal Editor for Fortnite）で動作しますか？

いいえ。TransitionFX は UEFN が制限しているランタイム機能に依存しています。具体的には、`SpawnActor` による PostProcessVolume の動的スポーン、`UMaterialInstanceDynamic` の生成とパラメータ操作、GameInstance サブシステム、および C++ プラグインのロードが挙げられます。これらはアーキテクチャ上の根本的な依存関係であり、軽微な非互換性ではないため、ビルドフラグや条件付きコンパイルで解決できるものではありません。Epic Games が将来的に UEFN のランタイム機能を拡張した場合には、サポートの可能性を改めて検討します。

---

## 応用・ベストプラクティス

### Q: エフェクトごとのマテリアルパラメータを実行時にオーバーライドする方法は？

`Play Transition And Wait`（または `StartTransition`）の `Override Params` ピンを使用します。`FTransitionParameters` 構造体を作成し、各マップに値を設定します。

**エフェクト別の主なパラメータ名：**

| エフェクト | パラメータ名 | 型 | 説明 |
| :--- | :--- | :--- | :--- |
| 全エフェクト共通 | `FadeColor` | Vector (LinearColor) | トランジションカラー（デフォルト: 黒） |
| Linear Wipe | `Angle` | Scalar (float) | ワイプの角度 |
| Split | `Angle` | Scalar (float) | 分割方向の角度 |
| Tiles / Polka Dots / Checkerboard / Random Tiles | `GridSize` | Scalar (float) | グリッドの分割数 / ドット数 |
| Blinds | `SplitCount` | Scalar (float) | ストライプ数 |
| Spiral | `SpinAmount` | Scalar (float) | 回転の強さ |
| Flower Iris | `Points` | Scalar (float) | 花びらの数 |
| Wavy Curtain | `Frequency` | Scalar (float) | 波の周波数 |
| Texture Mask | `MaskTexture` | Texture | カスタムグレースケールマスク |

> **Note:** パラメータ名はマテリアルの実装に依存します。正確なパラメータ名はマスターマテリアルをマテリアルエディタで開いて確認してください。

### Q: トランジションごとに異なるサウンドを設定できますか？

はい。各 `TransitionPreset` データアセットには `Transition Sound`、`Sound Volume`、`Sound Pitch` プロパティがあります。異なるプリセットに異なるサウンドアセットを割り当てるだけです。トランジション再生時は、アクティブなプリセットに設定されたサウンドが使用されます。

### Q: リストからランダムにトランジションを再生する方法は？

`Play Random Transition And Wait` ノードを使用します。`Presets` ピンに `TransitionPreset` 参照の配列を渡します。ノードはランダムに 1 つを選択して再生します。

```
Play Random Transition And Wait
├─ Presets   : [DA_Iris, DA_Diamond, DA_Spiral, DA_Hexagon]
├─ Mode      : Forward
└─ Play Speed: 1.0
```

重み付きランダムや直前のエフェクトの繰り返し回避が必要な場合は、Blueprint 側で選択ロジックを管理し、選択したプリセットで `Play Transition And Wait` を使用してください。

### Q: 再生速度を動的に変更できますか？

`TransitionManagerSubsystem` の `SetPlaySpeed` をトランジション再生中にいつでも呼び出せます。値は最小 0.01 にクランプされます。

```
Get Game Instance Subsystem (TransitionManagerSubsystem)
    └─ Set Play Speed
        └─ Play Speed: 2.0（2倍速）
```

使用例：
- プレイヤーが「スキップ」ボタンを押した際にトランジションを高速化する
- ドラマチックな演出のためにトランジションを遅くする
- ゲームプレイイベントとトランジション速度を同期させる
