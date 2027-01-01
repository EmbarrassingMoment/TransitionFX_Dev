# TransitionFX FAQ

Frequently asked questions about the TransitionFX plugin.

---

## Table of Contents

- [Troubleshooting](#troubleshooting)
- [Specifications & Behavior](#specifications--behavior)
- [Advanced Usage & Best Practices](#advanced-usage--best-practices)

---

## Troubleshooting

### Q: The transition doesn't appear at all. What could be the cause?

Check the following in order. Items 2–4 can be checked without playing: right-click the preset and choose `Asset Actions` > `Validate Assets`.

1. **Preset is not set:** Ensure the `Preset` pin of the node is connected. If `nullptr` is passed, an error is logged and `ForceClear` is called internally.
2. **Material is not assigned:** Open your `TransitionPreset` data asset and confirm that `Transition Material` is set. If the material is missing, the transition will not render.
3. **`Progress` parameter is missing from the material:** All transition materials require a scalar parameter named `Progress`. If it does not exist, the effect will not animate (an error is output to the log).
4. **Effect Class is not set:** Confirm that `Effect Class` is set to `PostProcessTransitionEffect` or `WidgetTransitionEffect` (or your custom effect class). New presets start with `PostProcessTransitionEffect`, so this only happens when the field was cleared. If it is not set, the transition does not start and an error naming the preset is logged. `WidgetTransitionEffect` requires a UI-domain material (`MI_Widget_*`); a PostProcess material will not render on the widget layer.
5. **Post Process settings conflict:** If your project already uses a Post Process Volume with extreme settings, it may visually interfere. Check the `Priority` value in the preset (default: 1000): it must be higher than the priority of your own volumes.

### Q: The transition freezes when the game is paused.

Check `bTickWhenPaused` in your `TransitionPreset`. It is `true` by default; when it is `false`, the transition stops while the game is paused and continues afterwards.

If the transition plays but the nodes after `Play Transition And Wait` do not run, the node is waiting in an actor or a Level Blueprint: Unreal does not update their latent nodes while the game is paused, so `Completed` fires after unpausing. In a widget Blueprint the node also finishes during the pause. In an actor, bind to `OnTransitionCompleted`, which fires during the pause as well, or enable `Tick Even when Paused`. An actor Blueprint also needs an active `Event Tick` for this: the greyed-out one in a new Blueprint does not count until something is connected to it.

### Q: The transition plays behind my UMG widgets / HUD.

That is the expected behavior of the default `PostProcessTransitionEffect`: PostProcess runs before Slate, so UI drawn above the viewport is never covered. Use one of the widget-layer presets (`DA_Widget_*`, available for 20 effects — see [Widget-Layer Variants](../README.md#widget-layer-variants) for the list) — they use `WidgetTransitionEffect`, which renders the same material on a full-screen overlay above your UI. If your own widgets still appear on top, raise the preset's `WidgetZOrder` (default `10000`). Effects without a widget-layer variant (such as Pixelate and Swirl, which resample the scene, and Slice) cannot cover UI; for those, hide the UI from `OnTransitionStarted` instead.

### Q: The widget-layer materials (`MI_Widget_*`) do not appear in the Transition Preview Panel.

This is a known limitation. The editor preview tool renders materials through a PostProcess volume and only lists the PostProcess-domain instances in `Materials/Instances/`, so the UI-domain `MI_Widget_*` materials cannot be previewed there. Verify widget-layer presets in PIE instead: the `L_ShowCase` sample level includes all `DA_Widget_*` presets, and `L_WidgetLayerSample` shows the coverage difference against the PostProcess path side by side.

### Q: I get an error about a missing Material Instance.

This typically occurs when:
- The material asset referenced by the preset has been **moved or renamed** in the Content Browser. Re-assign the material in the preset.
- The plugin content has not been properly copied to the project. Ensure the `Plugins/TransitionFX/Content/Materials/` directory exists and contains the `M_Transition_*.uasset` files.
- If using the `TextureMask` effect, confirm that your mask texture has **sRGB unchecked** and Compression set to **Masks (no sRGB)** or **Grayscale**.

### Q: The bundled presets (`DA_*`) are missing from an asset picker.

TransitionFX's own pickers always list the plugin's content: the `TransitionPreset` / `TransitionSequence` pins of Blueprint nodes (such as **Preset** on *Play Transition And Wait*), the **Preset** of each Transition Sequence entry, and **Transition Material** in a preset. Other pickers — for example a Blueprint variable or a property of your own whose type is `TransitionPreset` — follow the editor's **Show Plugin Content** setting, which is off by default before UE 5.8. Turn it on from the Content Browser's **Settings** menu, or add `meta = (ForceShowPluginContent)` to your own C++ properties.

---

## Specifications & Behavior

### Q: How does auto input blocking work during transitions?

When `bAutoBlockInput` is `true` in the preset (the default), the subsystem makes the first local player's controller ignore movement and look input (`SetIgnoreMoveInput` / `SetIgnoreLookInput`) when the transition starts, and hides the player's HUD (`AHUD`) and virtual joystick. Both are undone when the effect leaves the screen: a completed Fade Out that still covers the screen keeps input blocked. This means:
- No additional Blueprint logic is needed. `StopTransition` and `ForceClear` unblock input as well.
- Only movement and look input is ignored. Other input, such as jump or fire actions and clicks on UI widgets, still arrives, and the mouse cursor is not changed. To stop those too, disable your buttons or call `Disable Input` from `OnTransitionStarted`.
- The player's pawn stays visible, and UMG widgets are not hidden.
- Input that your game has blocked itself, for example for a cutscene, stays blocked after the transition. A HUD that was already hidden when the transition started stays hidden. If you hide it while the transition is running or covers the screen, the end of the fade-in shows it again: hide it after the `Completed` pin of the fade-in (`OnTransitionCompleted` is too early), or turn `bAutoBlockInput` off in the presets of both fades.

### Q: Does TransitionFX work with ServerTravel / seamless travel?

TransitionFX runs as a **GameInstance Subsystem**, so the subsystem itself survives level transitions including `ServerTravel`. `OpenLevelWithTransition` always calls `Open Level`, so for `ServerTravel` build the transition from its parts, on every client:

1. Play a Fade Out.
2. Before the travel starts, call `PrepareAutoReverseTransition(Preset, Duration)`. It plays the fade-in as soon as the next level has loaded.

The fade-in is triggered by `PostLoadMapWithWorld`, which the engine also fires at the end of a seamless travel. During a seamless travel, the transition map is visible between the two fades. This has not been tested in a multiplayer session.

### Q: How does the object pooling system work?

The subsystem maintains an internal pool of transition effect instances (`TMap<UClass*, FTransitionEffectPool>`). When a transition ends, the effect object is returned to the pool instead of being destroyed. The next time the same effect class is requested, a pooled instance is reused.

- **Pool cap:** Maximum **3 instances per effect class** by default. Configurable via **Project Settings > Plugins > TransitionFX > `MaxPoolSizePerEffectClass`** (set to 0 to disable pooling).
- **Excess handling:** Instances beyond the cap are dereferenced and handled by Unreal's Garbage Collector.
- **No user configuration required** — pooling is fully automatic with sensible defaults.

### Q: Can I change volume and pitch dynamically during playback?

No. The `SoundVolume` and `SoundPitch` values in the `TransitionPreset` are applied at the moment the sound starts playing. There is no API to change them while a transition is in progress. If you need dynamic audio control, manage your audio separately using the `OnTransitionStarted` delegate to trigger your own audio logic.

### Q: Why does TransitionFX use a GameInstance Subsystem instead of a PlayerController component?

GameInstance Subsystems persist across level transitions. This is essential because a typical transition sequence — Fade Out, Open Level, Fade In — spans two different levels. A PlayerController component would be destroyed when the old level unloads, losing the transition state. The GameInstance Subsystem maintains all state (pending preset, auto-reverse flag, etc.) seamlessly across the level boundary.

### Q: What modules does TransitionFX depend on?

The runtime module (`TransitionFX`) depends on:
- `Core`, `CoreUObject`, `Engine` — Standard engine modules
- `Slate`, `SlateCore` — UI framework (for the widget-layer overlay)
- `DeveloperSettings` — Project settings

The editor module (`TransitionFXEditor`) additionally depends on `UnrealEd` and related editor modules.

No third-party dependencies are required.

### Q: What is the Latent Action pattern?

Latent Actions are a UE Blueprint feature that allows a node to **pause execution** until an asynchronous operation completes. In TransitionFX, `Play Transition And Wait` is a Latent Action — it starts the transition and holds the execution pin until the transition finishes, then fires the `Completed` pin. This eliminates the need for manual timer checks, polling, or callback binding for basic use cases.

### Q: Can I use TransitionFX in a commercial project?

Yes. TransitionFX is released under the **MIT License**, which permits commercial use, modification, and distribution with no restrictions beyond including the license notice. See the `LICENSE` file in the repository root.

### Q: Does TransitionFX work with UEFN (Unreal Editor for Fortnite)?

No. TransitionFX relies on runtime features that UEFN restricts, including dynamic PostProcessVolume spawning via `SpawnActor`, `UMaterialInstanceDynamic` creation and parameter manipulation, GameInstance Subsystems, and C++ plugin loading. These are fundamental architectural dependencies, not minor incompatibilities, so a simple build flag or conditional compilation cannot resolve them. If Epic Games expands UEFN's runtime capabilities in the future, we will re-evaluate support.

---

## Advanced Usage & Best Practices

### Q: How do I override material parameters at runtime for each effect?

Use the `Override Params` pin on `Play Transition And Wait` (or `StartTransition`). Create an `FTransitionParameters` struct and populate its maps:

**Common parameter names by effect:**

| Effect | Parameter Name | Type | Description |
| :--- | :--- | :--- | :--- |
| All | `FadeColor` | Vector (LinearColor) | Transition color (default: black) |
| Linear Wipe | `Angle` | Scalar (float) | Wipe angle in degrees |
| Split | `Angle` | Scalar (float) | Split direction angle |
| Tiles / Polka Dots / Checkerboard / Random Tiles | `GridSize` | Scalar (float) | Number of grid cells / dots |
| Blinds | `SplitCount` | Scalar (float) | Number of stripes |
| Spiral | `SpinAmount` | Scalar (float) | Rotation intensity |
| Flower Iris | `Points` | Scalar (float) | Number of petals |
| Wavy Curtain | `Frequency` | Scalar (float) | Wave frequency |
| Texture Mask | `MaskTexture` | Texture | Custom grayscale mask |

> **Note:** Parameter names depend on the material implementation. Open the master material in the Material Editor to see the exact parameter names available.

### Q: Can I set different sounds for each transition?

Yes. Each `TransitionPreset` data asset has its own `Transition Sound`, `Sound Volume`, and `Sound Pitch` properties. Simply assign different sound assets to different presets. When a transition plays, it uses the sound configured in the active preset.

### Q: How do I play a random transition from a list?

Use the `Play Random Transition And Wait` node. Pass an array of `TransitionPreset` references to the `Presets` pin. The node will randomly select one and play it.

```
Play Random Transition And Wait
├─ Presets   : [DA_Iris, DA_Diamond, DA_Spiral, DA_Hexagon]
├─ Mode      : Forward
└─ Play Speed: 1.0
```

If you need weighted randomness or to avoid repeating the last effect, manage the selection in your own Blueprint logic and use `Play Transition And Wait` with the chosen preset.

### Q: How do I change playback speed dynamically?

Call `SetPlaySpeed` on the `TransitionManagerSubsystem` at any time during a transition. The value is clamped to a minimum of 0.01.

```
Get Game Instance Subsystem (TransitionManagerSubsystem)
    └─ Set Play Speed
        └─ Play Speed: 2.0  (double speed)
```

Use cases:
- Speed up transitions when the player presses a "skip" button.
- Slow down a transition for a dramatic reveal.
- Synchronize transition speed with gameplay events.
