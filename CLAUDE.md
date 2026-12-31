# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

This file covers **developing the plugin and this sample project**. If you are helping someone **use** TransitionFX in their own project, read `Plugins/TransitionFX/AGENTS.md` instead (it ships with the plugin; `docs/AI_AGENT_GUIDE_EN.md` explains how users point their agent at it).

## Build & Setup

This is an Unreal Engine plugin project: the `TransitionFX` plugin targets UE 5.5+, while this sample/dev project is set up for UE 5.8 (its targets use `BuildSettingsVersion.V7`, which requires UE 5.7+). There are no CLI build scripts — all compilation happens through the UE editor or Visual Studio 2022.

**Setup steps:**
1. Right-click `TransitionFX_Dev.uproject` → **Generate Visual Studio project files**
2. Open `TransitionFX_Dev.uproject` in UE 5.8; click **Yes** to rebuild missing modules
3. First launch compiles shaders (several minutes)

**Requirements:** Visual Studio 2022 (C++ Game Development workload), UE 5.8 for this project (the plugin itself supports UE 5.5+), Windows with DX12/SM6 GPU.

**Testing:** Only the input block of `bAutoBlockInput` has automated tests: `Source/TransitionFX_Dev/Tests/InputLockTests.cpp`, run headlessly with the commands at the top of the file (standalone, listen server host, network client). Test everything else manually using:
- The `L_ShowCase` level (58 presets: 36 of the 37 PostProcess effects — only `DA_LinearWipe` is not referenced — plus the 21 `DA_Widget_*` presets. The preset list lives in the level Blueprint's `PostProcess` variable — a soft-object array, kept in alphabetical order; `Plugins/DevMaterialTools/Tools/register_widget_presets.py` appends missing widget presets headlessly, or the presets named in `TFX_PRESETS`)
- The in-editor **Transition Preview Panel** (real-time playback with easing, speed and size controls)
- The `L_WidgetLayerSample` level (widget-layer verification: the right half of the screen is an opaque UMG panel and `WBP_WidgetLayerSample` plays each `DA_Widget_*` preset or its PostProcess counterpart, so the coverage difference is obvious. Logic is C++ in the sample project module — `Source/TransitionFX_Dev/WidgetLayerSampleWidget.*` and `WidgetLayerSampleActor.*` — and both assets are regenerated headlessly by `Plugins/DevMaterialTools/Tools/build_widget_layer_sample.py`; after adding widget presets, `update_widget_layer_sample_presets.py` refreshes only the WBP's preset lists; see `docs/WIDGET_LAYER_SAMPLE.md`)

## Architecture

TransitionFX is a **data-driven, GameInstance-scoped** transition system built on two C++ modules:

### Module Boundaries

| Module | Path | Role |
|--------|------|------|
| `TransitionFX` (Runtime) | `Plugins/TransitionFX/Source/TransitionFX/` | Core state machine, effect rendering, Blueprint API |
| `TransitionFXEditor` (Editor) | `Plugins/TransitionFX/Source/TransitionFXEditor/` | Preview panel, GIF exporter, asset type actions |

### Data Flow

```
Blueprint / C++ call
        ↓
UTransitionBlueprintLibrary  (latent actions — PlayTransitionAndWait, OpenLevelWithTransition)
        ↓
UTransitionManagerSubsystem  (GameInstance subsystem — state machine, pooling, event broadcasting)
        ↓
ITransitionEffect
  ├─ UPostProcessTransitionEffect  (PostProcess volume + dynamic material instance; below UMG/Slate)
  └─ UWidgetTransitionEffect       (full-viewport Slate SImage + UI-domain dynamic material; above UMG/Slate)
        ↓
Material parameter "Progress" [0.0→1.0] drives SDF shader on screen
```

### Core Classes

| Class | File | Role |
|-------|------|------|
| `UTransitionManagerSubsystem` | `Public/TransitionManagerSubsystem.h` | Central tick-driven state machine; manages effect pool, audio, input blocking, level transitions, and sequences |
| `UTransitionPreset` | `Public/TransitionPreset.h` | Data Asset holding all config: effect class, material, duration, easing, audio, input blocking |
| `ITransitionEffect` | `Public/ITransitionEffect.h` | Interface for effect implementations (`Initialize`, `UpdateProgress`, `Cleanup`, `SetInvert`) |
| `UPostProcessTransitionEffect` | `Public/PostProcessTransitionEffect.h` | Concrete implementation: creates a PostProcess volume + dynamic material instance |
| `UWidgetTransitionEffect` | `Public/WidgetTransitionEffect.h` | Concrete implementation for the widget layer: full-viewport Slate `SImage` with a UI-domain dynamic material, added via `AddViewportWidgetContent` at `UTransitionPreset::WidgetZOrder`; covers UMG/Slate UI |
| `TransitionFXMaterialUtils` | `Public/TransitionFXMaterialUtils.h` | The material contract shared by both effect classes: `AcquireTransitionMID()` (create-or-reuse the MID, reject materials without `Progress`), `SetInvert()`, `ApplyParameters()` (scalar/vector/texture overrides). Only the MID: display surface and MID lifetime stay in each effect |
| `TransitionFXEasing` | `Public/TransitionFXEasing.h` | `TransitionFXEasing::Apply()` — easing math used by the subsystem and the editor preview; `UTransitionBlueprintLibrary::ApplyEasing` is the Blueprint wrapper |
| `UTransitionBlueprintLibrary` | `Public/TransitionBlueprintLibrary.h` | Blueprint-callable latent actions and helper nodes |
| `UTransitionSequence` | `Public/TransitionSequence.h` | Data Asset for chaining multiple transitions; each `FTransitionSequenceEntry` holds preset, mode, duration override, delay |
| `UTransitionSequencePlayer` | `Public/TransitionSequencePlayer.h` | Internal sequence playback engine owned by the subsystem; owns step/loop/delay state and starts each entry through the subsystem's `BeginTransition()` |
| `UTransitionFXConfig` | `Public/TransitionFXConfig.h` | Compile-time constants: material parameter names (`Progress`, `Invert`, `FadeColor`), default asset path |
| `UTransitionFXSettings` | `Public/TransitionFXSettings.h` | `UDeveloperSettings`-based project settings (Project Settings > Plugins > TransitionFX): effect pool cap |

### Effect Pool

`UTransitionManagerSubsystem` maintains a `TMap<UClass*, FTransitionEffectPool>` capped per class by `UTransitionFXSettings::MaxPoolSizePerEffectClass` (default 3, Project Settings > Plugins > TransitionFX). Always return effects to the pool via `CleanupAndPoolCurrentEffect()` / `ReleaseEffect()` — never destroy them directly. Pooled effects keep their dynamic material (reused when the next preset has the same material), but `Cleanup()` must leave nothing in the world: the subsystem drops effects that do not fit in the pool without telling them, so the PostProcess volume is destroyed in `Cleanup()`.

### Easing

Easing is applied in the subsystem's `Tick()` using `ETransitionEasing` (12+ built-in curves + `UCurveFloat` custom); the math is `TransitionFXEasing::Apply()`. The raw `[0,1]` progress is eased before being written to the material's `Progress` parameter.

### Tick

The subsystem ticks as a tickable object without a world: it gets the raw frame time (no time dilation, not stopped by pause) and runs after the world tick. `LimitDeltaTime()` drops the long frame of a level load and caps other long frames at `TransitionFXConfig::MaxTickDeltaTime`; `IsFrozenByPause()` implements `bTickWhenPaused`. Event handlers may start, stop or replace transitions, so `Tick()` compares `TransitionSerial` after every broadcast and returns if the transition it was updating is gone.

### Input Blocking

`BlockInput()` / `UnblockInput()` use the controller's ignore-input counters, not cinematic mode, and record what they have changed (controller, counters, HUD), so that they undo only that. `UpdateInputBlock()` runs every tick and applies the block to a new controller or HUD, and again after a possession, which resets the counters (on a network client twice, see `AcknowledgedPawn`). It does not touch the counters otherwise: a game may call `SetIgnoreMoveInput(false)` to give control back early. A tick that finds a counter at 0 takes that as such a release, and `UnblockInput()` then leaves that counter alone (a release and a new lock within one frame cannot be told apart). In the controller's new-pawn event the game's possession events have already run, so a counter above 0 can be the game's own lock: `HasPossessionResetBlock()` decides whether the block has to be added to it. Possessing the same pawn again fires that event only for the unpossess (`bHasUnpossessed`), so the next tick handles the possession.

### Level Transition Pattern

`OpenLevelWithTransition()` (the latent `OpenLevelWithTransitionAndWait` node calls it too, and only waits) works in two steps:
1. Fade-out completes → `CompleteTransition()` queues the level, and the `Tick()` of the next frame opens it (`OpenQueuedLevel()`), so that latent nodes can fire `Completed` before the world is gone
2. `OnPostLoadMapWithWorld()` fires → auto-reverse fade-in plays, unless `BeginPlay` of the new level (which runs before it) has already started the next level transition

`PrepareAutoReverseTransition()` stores state so it survives level unload.

### Sequence System

Sequence playback logic lives in `UTransitionSequencePlayer` (Phase 2 extraction complete), a `UObject` owned by `UTransitionManagerSubsystem` (its Outer) and created lazily on the first `PlaySequence()` call. The subsystem remains the Blueprint-facing API: it validates sequences and forwards `PlaySequence`/`StopSequence` to the player, which starts one transition per entry and broadcasts the subsystem's `OnSequenceStepChanged`/`OnSequenceCompleted` delegates. The subsystem ticks the player and tells it when a step has completed (`OnStepCompleted()`); it does not bind to `OnTransitionCompleted`. Entries start through `BeginTransition()`, while a call of `StartTransition()` from outside cancels the sequence.

## Key Files

```
Plugins/TransitionFX/
├── Source/TransitionFX/
│   ├── Public/
│   │   ├── TransitionManagerSubsystem.h   ← all public API + delegates
│   │   ├── TransitionPreset.h             ← data asset schema
│   │   ├── ITransitionEffect.h            ← effect interface
│   │   ├── TransitionBlueprintLibrary.h   ← Blueprint nodes
│   │   ├── TransitionSequence.h           ← sequence data asset
│   │   ├── TransitionSequencePlayer.h     ← sequence playback engine
│   │   ├── TransitionFXConfig.h           ← material param name constants
│   │   └── TransitionFXSettings.h         ← project settings (effect pool cap)
│   └── Private/
│       ├── TransitionManagerSubsystem.cpp ← core tick loop + state machine
│       ├── TransitionSequencePlayer.cpp   ← sequence step/loop/delay logic
│       └── TransitionBlueprintLibrary.cpp ← latent action implementations
├── Source/TransitionFXEditor/
│   ├── Public/TransitionPreviewPanel.h    ← editor preview UI
│   └── Private/
│       ├── STransitionPreviewPanel.cpp    ← preview panel UI + playback
│       ├── TransitionPreviewGifCapture.cpp ← single-GIF capture engine (frames/encode/save)
│       ├── TransitionPreviewBatchCaptureDriver.cpp ← dev-tools batch GIF workflows (TRANSITIONFX_DEV_TOOLS)
│       ├── TransitionFXGraphPinFactory.cpp ← Preset/Sequence BP pin picker that always lists plugin content (never touch the editor-wide Show Plugin Content setting)
│       └── GifEncoder.cpp                ← GIF89a encoder for docs
└── Content/
    ├── Data/          ← 59 DA_*.uasset presets (37 effects + DA_FadeToBlack + 21 DA_Widget_*) + Sequence/ sample
    ├── Materials/     ← M_Transition_*.uasset master materials + instances
    │   └── Widget/    ← M_Widget_*.uasset UI-domain variants + Instances/MI_Widget_* (generated by DevMaterialTools/Tools/build_widget_material.py)
    └── MaterialFunctions/  ← 14 reusable SDF helper functions
```

## Conventions

- **PCH**: `PCHUsage = UseExplicitOrSharedPCHs` — always include the module's own header explicitly.
- **UPROPERTY Transient**: All runtime state (pool, current effect, audio component) uses `UPROPERTY(Transient)` to avoid serialization.
- **Weak pointers for cache**: `TWeakObjectPtr` for actors such as `InputBlockedController` to handle destruction safely.
- **Category**: All `UFUNCTION`/`UPROPERTY` use `Category = "TransitionFX"` or `"TransitionFX|Sequence"`.
- **No Blueprint-only builds assumption**: The plugin must work for both Blueprint-only and C++ projects; keep all required logic in the Runtime module.
- **Plugin content is saved with UE 5.5**: any `.uasset` that the UE 5.8 sample project saves under `Plugins/TransitionFX/Content` gets a package version that UE 5.5/5.6 refuse to load (59 assets shipped that way in 1.4.0–1.6.0; fixed in 1.6.1). Never save plugin assets from the 5.8 editor or the 5.8 `pythonscript` commandlet. Author them in a UE 5.5 project that contains the plugin (built with UE 5.5 `RunUAT BuildPlugin`) and DevMaterialTools, run the `Plugins/DevMaterialTools/Tools/` builders there, then copy the changed files back. `check_plugin_asset_versions.py` must pass before committing (the release workflow runs it); `dump_plugin_assets.py` + `compare_plugin_dumps.py` verify a 5.5 rebuild against the previous content in UE 5.8. Builders must use `DevMaterialTools.get_material_expressions` / `get_material_function_expressions`, not the `MaterialEditingLibrary` versions (UE 5.6+ only).

## Platform & Compatibility Notes

- **Win64 and Linux** (`PlatformAllowList` in `TransitionFX.uplugin`). Win64 (DX12 SM6) is the primary, fully tested platform. Mac, console and mobile are not built — SDF effects are GPU-bound.
- **Linux (Vulkan SM5) is less tested.** Check it from Windows with `RunUAT BuildPlugin -TargetPlatforms=Linux`; `LINUX_MULTIARCH_ROOT` must point to the clang toolchain version in the engine's `Engine/Config/Linux/Linux_SDK.json` (UE 5.5 and 5.8 need different ones). `BuildPlugin` without `-TargetPlatforms` also builds Linux on engines with the Linux target installed. Verified 2026-11-01: runtime module cross-compiles in UE 5.5 and 5.8, Vulkan cook is clean, and a packaged Linux build passes the full preset smoke test on Mesa software Vulkan (llvmpipe) in WSL. Open: the editor module has never been built on a Linux host, and Dissolve (PostProcess and widget; Noise node `Fast Gradient - 3D Texture`) renders as broken stripes on llvmpipe, not yet checked on a real Linux GPU.
- **Not compatible with UEFN** (Unreal Editor for Fortnite).
- **PostProcess limitation**: `UPostProcessTransitionEffect` does not cover UMG/Slate UI layers. `UWidgetTransitionEffect` (full-viewport Slate `SImage` via `AddViewportWidgetContent`, preset `WidgetZOrder`) does, but only for effects with a canonical `SceneTexture → Lerp` final stage; scene-resampling effects (Pixelate, Swirl) and the A/B-swapped Slice master are deliberately unsupported on the widget layer.
- **Single active transition**: One subsystem per GameInstance; no simultaneous transitions.
- **No multiplayer replication**: Operates locally per client.

## CI/CD

`.github/workflows/release.yml` triggers on version tags (`v*`) to check that every plugin asset loads in UE 5.5 (`check_plugin_asset_versions.py`), build a distribution ZIP (excluding binaries/intermediates), parse CHANGELOG.md, and publish a GitHub release.
