<p align="center">
  <img src="docs/images/header.webp" alt="TransitionFX – Transition Manager & Effects Library" width="100%">
</p>

# TransitionFX

[![Available on Fab](https://img.shields.io/badge/Fab-Available-0096FF?style=flat&logo=epicgames&logoColor=white)](https://www.fab.com/listings/82f9a51f-52e6-4a01-a637-43a4dac76c0a)
[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.5%2B-black?style=flat&logo=unrealengine&logoColor=white)](https://www.unrealengine.com/)
[![Version](https://img.shields.io/badge/Version-1.8.2-brightgreen?style=flat)](CHANGELOG.md)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow?style=flat)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Win64%20%7C%20Linux-blue?style=flat)](Plugins/TransitionFX/TransitionFX.uplugin)
[![Blueprint](https://img.shields.io/badge/Blueprint-Ready-9B59B6?style=flat&logo=unrealengine&logoColor=white)](https://www.fab.com/listings/82f9a51f-52e6-4a01-a637-43a4dac76c0a)
[![Sponsor](https://img.shields.io/badge/Sponsor-EmbarrassingMoment-ff69b4?style=flat&logo=github-sponsors&logoColor=white)](https://github.com/sponsors/EmbarrassingMoment)

> 日本語版はこちら → [README.ja.md](README.ja.md)

## Description
TransitionFX is a lightweight and advanced procedural screen transition system for Unreal Engine 5.
It renders high-quality transitions based on SDF (Signed Distance Field) math without using textures, and can be implemented from Blueprints with just a single node.

## Design Philosophy

TransitionFX is designed with the top priority of enabling **indie and small-team developers to easily add transition effects to their games after the fact**. The goal is to incorporate high-quality transitions into games without requiring a dedicated tech artist and with minimal additional code.

## Features
*   **Procedural Rendering:** Texture-less SDF-based rendering ensures no degradation at any resolution and automatically corrects aspect ratio distortion.
*   **Two Rendering Paths:** PostProcess (default) or a full-screen widget-layer overlay that also covers UMG/Slate UI — switch by preset, same Blueprint API. See [Widget-Layer Variants](#widget-layer-variants).
*   **Design-First Workflow:**
    *   **Data Asset Driven:** Manage transition patterns, duration, and curves as reusable "Presets".
    *   **Auto Input Blocking:** Automatically handles player input blocking during transitions.
    *   **Pause Support:** Works smoothly even when the game is paused.
*   **Versatile Control:**
    *   **Forward / Reverse:** Control "Fade Out" and "Fade In" with a single preset using Transition Modes.
    *   **Speed Control:** Dynamic playback speed adjustment via `SetPlaySpeed`.
    *   **Hold:** Pause with the screen covered via `bHoldAtMax` and resume with `ReleaseHold`, for example for a [loading screen](docs/QUICKSTART_EN.md#step-4-application-to-loading-screens).
*   **Audio Integration:** Synchronize Sound Effects (SFX) with your transitions. The system manages the audio lifecycle, ensuring sounds play on start and stop automatically if the transition is cancelled.
*   **Event System:** Access `OnTransitionStarted`, `OnTransitionCompleted`, and `OnTransitionHoldStarted` delegates for precise gameplay logic timing, plus `OnTransitionProgressChanged` and `OnProgressThresholdReached` for progress-driven logic.
*   **Sequence Playback:** Chain multiple transitions together using a `TransitionSequence` data asset, with per-entry duration overrides, inter-step delays, and optional looping.
*   **Level Transitions:** `Open Level With Transition` fades out, opens the level, and fades back in on the new level automatically.
*   **Editor Preview Tool:** Preview PostProcess transitions in the editor without PIE, with play, reverse, loop, speed, and scrubbing controls plus built-in GIF capture. See the [Preview Tool Manual](docs/TransitionFX_PreviewTool_Manual.md).

## Requirements & Platform Support

*   **Engine Version:** Unreal Engine **5.5** or later.
*   **Project Type:** Works with both **C++ and Blueprint-only** projects. No C++ coding is required for standard use.
*   **Rendering:** PostProcess presets (`PostProcessTransitionEffect`) require a PostProcess-capable rendering pipeline (Deferred, or Forward with PostProcess enabled). Widget-layer presets (`WidgetTransitionEffect`) draw through Slate instead.
*   **Platforms:** Win64 (DirectX 12 / SM6) and Linux (Vulkan). Linux is less tested than Win64, and the Unreal Editor on Linux has not been tested.

## Sample Project

A ready-to-use sample project is available on the [Releases page](https://github.com/EmbarrassingMoment/TransitionFX_Dev/releases).
It includes the full plugin source and two sample levels:

*   **`L_ShowCase`:** Plays 58 presets. See [ShowCase Level](docs/SHOWCASE_LEVEL.md) (Japanese).
*   **`L_WidgetLayerSample`:** Covers half the screen with an opaque UMG panel so you can compare widget-layer presets with their PostProcess counterparts. See [Widget Layer Sample](docs/WIDGET_LAYER_SAMPLE.md) (Japanese).

▶ [Watch the sample video on YouTube](https://www.youtube.com/watch?v=L8d-S7VqaMs&feature=youtu.be)

**Requirements:** Unreal Engine 5.8, Windows, DirectX 12 / SM6, Visual Studio 2022 (Game Development with C++ workload)

1. Download `TransitionFX_SampleProject_vX.X.X.zip` from the Releases page.
2. Extract the zip to a folder (avoid paths with spaces or non-ASCII characters).
3. Right-click `TransitionFX_Dev.uproject` and select **"Generate Visual Studio project files"**.
4. Open `TransitionFX_Dev.uproject`. When prompted to rebuild missing modules, click **Yes**.
5. The editor opens the `L_ShowCase` level by default. Press **Play** to explore the effects (or open `L_WidgetLayerSample` to compare the two rendering paths).

> **Note:** The first launch will compile shaders, which may take several minutes.

## Installation

### Option A: Install from Fab (Recommended)
1. Get the plugin from [Fab](https://www.fab.com/listings/82f9a51f-52e6-4a01-a637-43a4dac76c0a).
2. In the Unreal Editor, open **Window > Fab** to open the Fab browser.
3. Find `TransitionFX` in your library and click **Add to Project**.
4. Enable `TransitionFX` in the editor plugins window.

### Option B: Manual Installation
1. Download `TransitionFX_SampleProject_vX.X.X.zip` from the [Releases page](https://github.com/EmbarrassingMoment/TransitionFX_Dev/releases), or clone this repository.
2. Copy the `Plugins/TransitionFX` folder into your project's `Plugins` directory (create `Plugins` if it does not exist).
3. Enable `TransitionFX` in the editor plugins window.

> **Note:** The Releases ZIP contains the plugin as source code only, without prebuilt binaries. It must be compiled for your engine, which requires Visual Studio 2022 with the Game Development with C++ workload. For a prebuilt plugin, use Option A.

![Plugins window with TransitionFX enabled](docs/images/install_enable_plugin.png)

## Quick Start

### 1. Create a Preset
Right-click in Content Browser > `Miscellaneous` > `Transition Preset`, and name it (e.g., `DA_FadeBlack`).
You can also choose `Miscellaneous` > `Data Asset` and pick the `Transition Preset` class:

![Pick Class For Data Asset Instance dialog with Transition Preset](docs/images/quickstart_create_data_asset.png)

*   **Effect Class:** `PostProcessTransitionEffect` (the default for new presets). Switch to `WidgetTransitionEffect` to also cover UMG/Slate UI — see [Widget-Layer Variants](#widget-layer-variants).
*   **Transition Material:** Select `MI_Transition_Fade` (or `MI_Transition_Iris`, `MI_Transition_Diamond`, etc. — the bundled presets use these instances of the `M_Transition_*` masters). Widget-layer presets use the matching `MI_Widget_*` instance instead.
*   **Default Duration:** Set duration in seconds (e.g., `1.0`).

For the other settings (color, easing, input blocking, audio, and more) and for checking a preset without playing it, see [Quick Start Guide, Step 1](docs/QUICKSTART_EN.md#step-1-preset-creation).

![Screenshot of the TransitionPreset detail panel showing all properties](docs/images/quickstart_preset_settings.png)

### 2. Call from Blueprint
Use the `Play Transition And Wait` node in your Level Blueprint or GameInstance.

![Play Transition And Wait Blueprint node](docs/images/quickstart_bp_play_node.png)

*   **Fade Out (Forward):**
    `Play Transition And Wait` (Preset: `DA_FadeBlack`, Mode: `Forward`, Speed: `1.0`)
    *(Screen stays black after completion)*

*   **Fade In (Reverse):**
    `Play Transition And Wait` (Preset: `DA_FadeBlack`, Mode: `Reverse`, Speed: `1.0`)
    *(Effect is removed automatically upon completion)*

*   **Random Play:**
    Use the `Play Random Transition And Wait` node to play a random transition from an array of presets.

### 3. Change Levels with a Transition
Use the `Open Level With Transition` node to fade out, open a level, and fade back in on the new level automatically. The latent `Open Level With Transition And Wait` node does the same and fires `Completed` when the fade-out has finished, just before the level is opened. It does not wait for the new level to finish loading.

![Open Level With Transition And Wait node](docs/images/quickstart_open_level_bp.png)

*   **Change Level:**
    `Open Level With Transition And Wait` (Level Name: `MainLevel`, Preset: `DA_FadeBlack`, Duration: `1.0`)
    *(Duration applies to both the fade-out and the fade-in)*

### 4. Events
`TransitionManagerSubsystem` has events for start, completion, hold, and progress that you can bind to. See [Quick Start Guide, Step 6](docs/QUICKSTART_EN.md#step-6-utilizing-events-delegates) for the list and how to bind them.

> For detailed steps, including the loading screen pattern and debugging, see the [Quick Start Guide](docs/QUICKSTART_EN.md).

## Documentation

| Document | Contents |
| :--- | :--- |
| [Quick Start Guide](docs/QUICKSTART_EN.md) ([日本語](docs/QUICKSTART_JP.md)) | Step-by-step setup, loading-screen pattern, debugging, and events |
| [API Reference](docs/API_Reference_EN.md) ([日本語](docs/API_Reference_JP.md)) | Details of every Blueprint node and C++ function |
| [FAQ](docs/FAQ_EN.md) ([日本語](docs/FAQ_JP.md)) | Troubleshooting and common questions |
| [Preview Tool Manual](docs/TransitionFX_PreviewTool_Manual.md) | Editor preview tool, GIF capture, and adding new transition materials |
| [ShowCase Level](docs/SHOWCASE_LEVEL.md) | Controls and preset list of the `L_ShowCase` sample level (Japanese only) |
| [Widget Layer Sample](docs/WIDGET_LAYER_SAMPLE.md) | The `L_WidgetLayerSample` level for comparing widget-layer and PostProcess presets (Japanese only) |
| [Roadmap](docs/ROADMAP_EN.md) ([日本語](docs/ROADMAP_JP.md)) | Planned features by priority, and what has already shipped |
| [AI Agent Guide](docs/AI_AGENT_GUIDE_EN.md) ([日本語](docs/AI_AGENT_GUIDE_JP.md)) | How to point Claude Code, Codex, Cursor, Copilot, etc. at the plugin's bundled `AGENTS.md` |
| [Changelog](CHANGELOG.md) | Release history |

## Transition Modes: Forward / Reverse / Invert

The `Invert` flag flips which area of the screen is covered — it is **not** the same as `Reverse` (which reverses playback direction).

> Both previews below use the **Box** effect with `Mode: Forward` to isolate the effect of the Invert flag.

| Invert | Behavior | Preview |
| :--- | :--- | :--- |
| **Off** (default) | Starts with the scene visible. The shape grows from the center and **covers** the screen. Standard Fade Out. | ![Forward Invert Off](docs/images/forward_invert_off.webp) |
| **On** | Starts with the screen covered. A hole of the same shape grows from the center and **reveals** the scene. | ![Forward Invert On](docs/images/forward_invert_on.webp) |

`Mode` and `Invert` combine into two ways to cover the screen and two ways to reveal it:

| Mode | Invert | Start → End | Look (for a shape that grows from the center) |
| :--- | :--- | :--- | :--- |
| Forward | Off | visible → covered | The shape grows from the center until it covers the screen. |
| Reverse | Off | covered → visible | The same animation backwards: the shape shrinks back to the center. |
| Forward | On | covered → visible | A hole of that shape opens from the center. |
| Reverse | On | visible → covered | The hole closes from the edges to the center, like a classic iris-out. |

> **Tip:** To achieve a Fade In without using `Reverse` mode, set `Mode: Forward` + `Invert: True`. `Open Level With Transition` plays its fade-in this way.

## Transition Sequences

For complex effects like "Fade to Black → Iris Open → Dissolve In", create a `TransitionSequence` data asset.

![Sequence sample: Fade (Forward) followed by Hexagon (Reverse)](docs/images/sequence_fade_hexagon.webp)

*The bundled `DA_SequenceSamples` asset: `DA_Fade` Forward, then `DA_Hexagon` Reverse, played back-to-back with one `Play Sequence And Wait` call.*

### Creating a Sequence
1. Right-click in Content Browser > `Miscellaneous` > `Transition Sequence`.
2. Add entries to the `Entries` array. Each entry specifies:
    - **Preset** — which transition to play
    - **Mode** — Forward / Reverse
    - **Duration Override** — 0 = use preset default
    - **Invert** — flip the mask
    - **Delay After** — seconds to wait before the next entry
    - **Override Params** — per-entry material parameter overrides
3. (Optional) Enable `bLoop` and set `LoopCount` for repeating sequences. `LoopCount = 0` with `bLoop = true` loops forever.

### Playing a Sequence
Use the `Play Sequence And Wait` latent node, or call `PlaySequence` on the subsystem.

### Events
- **OnSequenceCompleted** — fires when the entire sequence finishes (after all loops).
- **OnSequenceStepChanged(int32 StepIndex)** — fires each time the sequence advances.

### Limitations
- Sequences cannot contain level transitions. Use `OpenLevelWithTransition` separately.
- Only one sequence can play at a time; starting a new one stops the previous.
- Calling `StartTransition` or `OpenLevelWithTransition` while a sequence is playing cancels the sequence.
- `bHoldAtMax` is not available inside a sequence; every entry plays to completion. Use `StartTransition` with `bHoldAtMax` for loading screens.
- `PlaySequence` is ignored while a level transition is pending.

## API Reference
See the [API Reference](docs/API_Reference_EN.md) for every Blueprint node and C++ function, with pin details and signatures.

## Built-in Effects

| Effect Name | Description | Preview |
| :--- | :--- | :--- |
| **Fade** | Standard opacity fade. Simple and lightweight. | ![Fade](docs/images/effect_fade.webp) |
| **Iris** | Classic circular wipe: a circle grows from the center until it covers the screen. Aspect ratio corrected. | ![Iris](docs/images/effect_iris.webp) |
| **Flower Iris** | An iris wipe in the shape of a flower with rounded petals. The number of petals and the flower's shape (sharpness) are adjustable. | ![Flower Iris](docs/images/effect_flower_iris.webp) |
| **Heart Iris** | A heart-shaped iris closes on the center and gives one heartbeat on the way. The heartbeat strength is adjustable (0 = a plain iris). | ![Heart Iris](docs/images/effect_heart_iris.webp) |
| **Diamond** | A diamond grows from the center until it covers the screen. Retro style. | ![Diamond](docs/images/effect_diamond.webp) |
| **Diamond Band Wipe** | A diamond grows from the center while the corners close in, leaving a diamond-shaped band that narrows until the screen is covered. | ![Diamond Band](docs/images/effect_diamond_wipe.webp) |
| **Box** | A simple square expanding from the center. Basic geometric transition. | ![Box](docs/images/effect_box.webp) |
| **Linear Wipe** | Directional wipe (adjustable Angle). Accurately covers the screen from edge to edge. | ![Linear Wipe](docs/images/effect_linear_wipe.webp) |
| **Sliding Doors** | A horizontal wipe where two panels slide from opposite sides and meet in the center, like elevator or airlock doors. | ![Sliding Doors](docs/images/effect_slidingdoor.webp) |
| **Corner Wipe** | A directional wipe that starts from a specified corner and expands diagonally until it covers the entire screen. The origin corner (0-3) can be dynamically selected. | ![Corner Wipe](docs/images/effect_cornerwipe.webp) |
| **Split** | A band opens from a line through the center and widens in both directions until it covers the screen. The angle of the line is adjustable (horizontal, vertical, diagonal). | ![Split](docs/images/effect_split.webp) |
| **Wavy Curtain** | A directional wipe similar to Linear Wipe, but with an animated wavy boundary like a curtain. | ![Wavy Curtain](docs/images/effect_wavy_curtain.webp) |
| **Radial Wipe** | Clock-like radial wipe. Supports smooth edges and adjustable start angle. | ![Radial Wipe](docs/images/effect_radial_wipe.webp) |
| **Fan** | A pinwheel-style wipe where angular blades sweep out from the center and rotate to cover the screen, like an opening folding fan. | ![Fan](docs/images/effect_fan.webp) |
| **Ripple Rings** | Concentric rings appear one after another from the center and grow thicker until they merge and cover the screen. Ring count, the delay between rings, and edge softness are adjustable. | ![Ripple Rings](docs/images/effect_ripple_rings.webp) |
| **Orbit Rings** | Each concentric ring is filled by its own clock-style sweep. Neighboring rings turn in opposite directions and start at different angles. Ring count, the delay between rings, and the gap between rings are adjustable. | ![Orbit Rings](docs/images/effect_orbit_rings.webp) |
| **Tiles** | The screen is divided into a grid, and square blocks grow in a diagonal wave from the top right to the bottom left. | ![Tiles](docs/images/effect_tiles.webp) |
| **Spiral Tiles** | Tiles pop in one after another along a rectangular spiral with two arms, which start at the top-left and bottom-right corners and close in the center of the screen. Column and row counts, the number of arms (1 or 2), and the number of tiles growing at once are adjustable. | ![Spiral Tiles](docs/images/effect_spiral_tiles.webp) |
| **Box Roll** | Boxes roll in from the right edge and stack up row by row until they cover the screen. Row count, roll speed, and per-column/per-row stagger are adjustable. | ![Box Roll](docs/images/effect_boxroll.webp) |
| **Equalizer** | LED equalizer bars bounce to their own rhythm while the overall level rises, then the gaps between them close to cover the screen. Bar and segment counts, tempo, bounce height and the gaps are adjustable. | ![Equalizer](docs/images/effect_equalizer.webp) |
| **Polka Dots** | A wave of expanding circles (halftone pattern) covers the screen. Pop and modern look. | ![Polka Dots](docs/images/effect_polka_dots.webp) |
| **Blinds** | Stylish stripe/venetian blind effect. Stripes expand and merge to cover the screen. | ![Blinds](docs/images/effect_blinds.webp) |
| **Slice** | Strips slide in from the top and the bottom in turn, with staggered timing, until they cover the screen. Slice count, softness, and stagger are adjustable. | ![Slice](docs/images/effect_slice.webp) |
| **Stripe Cascade** | The screen is divided into stripes that wipe closed one after another with a staggered delay, cascading across the screen. Stripe count, direction (4-way), stagger delay, and edge softness are adjustable. | ![Stripe Cascade](docs/images/effect_stripe_cascade.webp) |
| **Chevron** | Stacked chevron (">") bands sweep across the screen, each band filling from its trailing edge. Band width, arrow slope, stagger and direction (Angle) are adjustable. | ![Chevron](docs/images/effect_chevron.webp) |
| **Spiral** | A turning spiral unrolls from the center until it covers the screen. Supports adjustable rotation spin and start angle. | ![Spiral](docs/images/effect_spiral.webp) |
| **Random Tiles** | A stochastic transition where grid tiles appear in a random order using procedural noise. | ![Random Tiles](docs/images/effect_random_tiles.webp) |
| **Dissolve** | A classic transition where the screen dissolves like mist or sand using procedural noise. | ![Dissolve](docs/images/effect_dissolve.webp) |
| **Wind** | A directional wipe with streak noise, simulating wind blowing the image away. | ![Wind](docs/images/effect_wind.webp) |
| **Cross Wipe** | A cross shape expands from the center, pushing the image into the four corners until it vanishes. | ![Cross Wipe](docs/images/effect_cross_wipe.webp) |
| **Texture Mask** | Uses a grayscale texture to determine the transition order (Black=Start, White=End). Supports custom mask textures via Parameter Overrides. | ![Texture Mask](docs/images/effect_texture_mask.webp) |
| **TV Switch Off** | A retro CRT TV turn-off effect. Collapses vertically into a line, then horizontally into a point. | ![TV Switch Off](docs/images/effect_tv_switch_off.webp) |
| **Hexagon** | A sci-fi style honeycomb wipe. A wave of hexagonal cells smoothly shrinks into their centers. | ![Hexagon](docs/images/effect_hexagon.webp) |
| **Triangle** | A stylish polygon-style wipe where sharp triangles grow in a ripple from the center until they merge and cover the screen. | ![Triangle](docs/images/effect_triangle.webp) |
| **Checkerboard** | A checkerboard pattern that tiles the screen and expands to cover it. Classic retro feel. | ![Checkerboard](docs/images/effect_checkerboard.webp) |
| **Pixelate** | A pixelation effect that progressively reduces the screen resolution until it fades out. | — |
| **Swirl** | The picture twists and is pulled into a vortex while a dark hole opens in the middle. Twist, zoom (Dive), hole size and fade timing are adjustable. A distortion effect, so PostProcess only. | ![Swirl](docs/images/effect_swirl.webp) |

> **Tip for Texture Masks:**
> When importing your mask textures, ensure you uncheck **sRGB** and set Compression Settings to **Masks (no sRGB)** or **Grayscale** for accurate value reading.

### Widget-Layer Variants

The PostProcess path cannot cover UMG/Slate widgets drawn above the viewport. For the most commonly used effects, a **widget-layer variant** is included: the same SDF material is rendered on a full-screen Slate overlay (`WidgetTransitionEffect`), so the transition covers your UI as well. Pick the `DA_Widget_*` preset instead of the `DA_*` one — the Blueprint API is identical.

| Effect | Widget-layer preset | Material instance |
| :--- | :--- | :--- |
| Fade | `DA_Widget_Fade`, `DA_Widget_FadeToBlack` | `MI_Widget_Fade` |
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

*   **Widget ZOrder:** Presets expose `WidgetZOrder` (default `10000`). Raise it if your own widgets use a higher Z-order.
*   **Not available on the widget layer:** **Pixelate**, **Swirl** and **Slice**. Pixelate and Swirl resample the scene, which an overlay cannot reproduce. Slice's material blends the scene in the reverse order from the other effects, which the widget-layer conversion does not support. Widget-layer variants of the remaining effects are planned for future releases.

| PostProcess (`DA_Iris`) — the UMG panel stays visible | Widget layer (`DA_Widget_Iris`) — the UMG panel is covered too |
| :--- | :--- |
| ![PostProcess Iris over UMG](docs/images/widget_layer_postprocess_iris.webp) | ![Widget-layer Iris over UMG](docs/images/widget_layer_widget_iris.webp) |

## Transition Timing & Easing
Control how the transition progresses over time using the `Easing Type` (`EasingType`) property in your Transition Preset. Names below are shown as they appear in the editor, with the C++ enum value in parentheses.

> All previews below use the **Iris** effect to isolate the difference in easing behavior.

| Easing Type | Description | Preview |
| :--- | :--- | :--- |
| **Linear** | Constant speed (Default). Good for simple fades. | ![Linear](docs/images/easing_linear.webp) |
| **Sine In** (`EaseInSine`) | Starts slow, accelerates smoothly. | ![EaseInSine](docs/images/easing_ease_in_sine.webp) |
| **Sine Out** (`EaseOutSine`) | Starts fast, decelerates smoothly. | ![EaseOutSine](docs/images/easing_ease_out_sine.webp) |
| **Sine In/Out** (`EaseInOutSine`) | Smooth acceleration at start and deceleration at end. | ![EaseInOutSine](docs/images/easing_ease_in_out_sine.webp) |
| **Cubic In** (`EaseInCubic`) | Starts slow with stronger acceleration. | ![EaseInCubic](docs/images/easing_ease_in_cubic.webp) |
| **Cubic Out** (`EaseOutCubic`) | Starts fast with stronger deceleration. | ![EaseOutCubic](docs/images/easing_ease_out_cubic.webp) |
| **Cubic In/Out** (`EaseInOutCubic`) | Pronounced ease at both ends. | ![EaseInOutCubic](docs/images/easing_ease_in_out_cubic.webp) |
| **Expo In** (`EaseInExpo`) | Near-still start, exponential acceleration. | ![EaseInExpo](docs/images/easing_ease_in_expo.webp) |
| **Expo Out** (`EaseOutExpo`) | Fast start, exponential deceleration. | ![EaseOutExpo](docs/images/easing_ease_out_expo.webp) |
| **Expo In/Out** (`EaseInOutExpo`) | Dramatic ease at both ends. | ![EaseInOutExpo](docs/images/easing_ease_in_out_expo.webp) |
| **Elastic Out** (`EaseOutElastic`) | Elastic overshoot at the end of the transition. | ![EaseOutElastic](docs/images/easing_ease_out_elastic.webp) |
| **Bounce Out** (`EaseOutBounce`) | Bouncing effect at the end of the transition. | ![EaseOutBounce](docs/images/easing_ease_out_bounce.webp) |
| **Custom Curve** (`Custom`) | Uses your own Float Curve asset assigned to `Progress Curve`. | — |

See [easings.net](https://easings.net/) for visualization of these curves.

## Performance Tips

Unreal Engine compiles shaders the first time they are used, so a transition can stutter the first time it plays. To avoid this, pass your most-used presets to `PreloadTransitionPresets` early, for example in the GameInstance's `Init`. For soft-referenced presets, `AsyncLoadTransitionPresets` loads them in the background.

See [Quick Start Guide, Step 2](docs/QUICKSTART_EN.md#step-2-initialization) for usage and code examples.

## Project Settings

The pool cap per effect class (default `3`, `0` disables pooling) is set with **Max Pool Size Per Effect Class** under **Edit > Project Settings > Plugins > TransitionFX**. See the [API Reference](docs/API_Reference_EN.md#object-pooling) for details.

## Limitations & Notes

*   **Single transition at a time:** Only one transition can play at a time. Starting a new transition will replace the currently active one.
*   **PostProcess-based rendering (default path):** `PostProcessTransitionEffect` renders the transition as a PostProcess effect. This means:
    *   The effect covers the rendered scene. The canvas HUD (`AHUD`), `stat` displays and on-screen debug messages are drawn after it and stay visible; `bAutoBlockInput` hides the HUD during the transition.
    *   UMG/Slate widgets are **not** covered by the transition.
    *   Use a `DA_Widget_*` preset (`WidgetTransitionEffect`) when the transition must cover UI, or use the `OnTransitionStarted` delegate to manually set widget visibility. See [Widget-Layer Variants](#widget-layer-variants).
*   **Multiplayer:** TransitionFX operates **locally on each client**. The subsystem runs per GameInstance, so it is inherently client-side. There is no built-in replication or server-side transition control.

## Roadmap

Planned features, their priorities, and what has already shipped are tracked in the [Roadmap](docs/ROADMAP_EN.md).

## Custom Effects

TransitionFX supports creating your own custom transition effects by implementing the `ITransitionEffect` interface.

1. Create a new C++ class that inherits from `UObject` and implements `ITransitionEffect`.
2. Implement the required methods: `Initialize`, `UpdateProgress`, `Cleanup`, `SetInvert`, and `SetParameters`.
3. In your `TransitionPreset`, set `Effect Class` to your custom class and assign your custom material.

See [`ITransitionEffect.h`](Plugins/TransitionFX/Source/TransitionFX/Public/ITransitionEffect.h) and [`PostProcessTransitionEffect`](Plugins/TransitionFX/Source/TransitionFX/Public/PostProcessTransitionEffect.h) for a reference implementation.

## FAQ

For common questions and troubleshooting, see the [FAQ](docs/FAQ_EN.md).

## Support & Contributing

*   **Bug reports and feature requests:** Open an issue on [GitHub Issues](https://github.com/EmbarrassingMoment/TransitionFX_Dev/issues/new/choose) using the **Bug Report** or **Feature Request** template.
*   **Pull requests:** Not accepted at this time. Please open an issue instead. See [CONTRIBUTING.md](CONTRIBUTING.md) for what to include in a report.

## License
MIT License
