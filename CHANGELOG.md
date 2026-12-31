# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/).

---

## [1.8.2] - 2026-12-24

### Changed

- Plugin version bumped to **1.8.2** (`TransitionFX.uplugin` `VersionName`); README (EN/JA) version badge updated to match.
- **`bTickWhenPaused` is on by default, and turning it off now works.** The setting had no effect before: every transition kept playing while the game was paused. That is now what the default says, so presets that never changed the setting play as in 1.8.1. A preset with the setting off freezes until the game is unpaused, except for the fade-out of a level transition, which always plays. If you had left the setting off and expected the transition to wait, turn it off again in the preset.
- **`bAutoBlockInput` no longer hides the player's pawn.** The setting is on in every bundled preset, and a third-person character was missing from the automatic fade-in after a level change and popped in when it ended. The HUD (`AHUD`) is still hidden, because it is drawn on top of post-process effects. To hide the pawn as before, call `Set Actor Hidden In Game` in `OnTransitionStarted`. Input is now blocked with `Set Ignore Move Input` / `Set Ignore Look Input` instead of the controller's cinematic mode: to give control back early, call these two with *false* instead of `Set Cinematic Mode`. Overrides of `SetCinematicMode` and checks of `bCinematicMode` no longer react to transitions.
- `Open Level With Transition And Wait` fires **Completed** as soon as the fade-out has completed, just before the level is opened. In 1.8.1 it fired in the frame in which the level was opened. `Force Clear` called from **Completed** therefore now cancels the level. A level that you open yourself from there still replaces it.
- C++: `UTransitionSequencePlayer` is driven by the subsystem instead of a world timer and a binding on `OnTransitionCompleted`. `Stop()` and `IsDispatchingStep()` are gone; use `UTransitionManagerSubsystem::StopSequence()`.
- README, FAQ, Quick Start and API Reference (EN/JA), the Preview Tool manual and `Plugins/TransitionFX/AGENTS.md` describe the changes above, and wrong statements in them are corrected: what `Invert` does in each mode, the descriptions of 8 effects, parameter names that do not exist (`Spin`, `RandomDelay`, `Intensity`), what `bAutoBlockInput` blocks, and which nodes cancel a level transition. New: how to use TransitionFX with `ServerTravel`.
- Dev tooling only: `fix_full_coverage.py` patches the five master materials listed under Fixed, and the widget-layer variants of three of them, in place.

### Fixed

- **The automatic fade-in is no longer skipped after a long level load.** The time the level took to load counted as time the fade-in had already played: after a load of 0.99 seconds, a 1 second fade-in was visible for 0.011 seconds. A long frame now advances a transition by 0.1 seconds at most, and by nothing before its first frame has been shown.
- **A transition started from an event no longer flashes.** A *Forward* transition started in a handler such as `OnTransitionCompleted` was drawn for one frame at the material's default `Progress`, half covered for most effects.
- **The preset's `Priority` counts.** The effect was blended as if its priority were 0, so the material of a post-process volume in the level could be drawn over a finished fade-out.
- **Input blocking releases exactly what it has blocked.** A sequence that went from a preset with `bAutoBlockInput` to one without it left movement and look input blocked for good. Ending a transition also showed a HUD that the game had hidden before the transition, and ended the cinematic mode of a Level Sequence that was playing. A dedicated server no longer blocks a remote player, and the block now also applies to a player controller that replaces the blocked one while the effect is on screen (a widget-layer hold across *Open Level*, a network client that joins a server).
- `Open Level With Transition` ignores repeated calls for the level that is already being opened. Clicking a button several times used to start the fade-out again each time.
- `Open Level With Transition And Wait` opens the level even if the object that called it is destroyed, or the game is paused, during the fade-out. The screen stayed covered for good before. `Open Level With Transition` opens the level even if all events are unbound from `OnTransitionCompleted` during the fade-out.
- Events that start, invert or stop a transition while another one is being updated (`OnTransitionProgressChanged`, `OnProgressThresholdReached`, `OnTransitionCompleted`) no longer make the new transition complete at once or a stopped one report completion. A handler of `OnSequenceStepChanged` that stops the sequence or starts another one no longer leaves the old entry playing, and `Invert Transition` no longer fires a threshold that was added while the screen was covered right at its start.
- `Stop Transition` during a sequence stops the sequence. Before, `Is Sequence Playing` stayed true and *Play Sequence And Wait* never finished. The delay between two entries is no longer stretched by slow motion, and like the entries themselves it goes on while the game is paused (unless `bTickWhenPaused` is off). An entry whose material has no `Progress` parameter no longer leaves the previous picture on the screen.
- Several game instances in one process (PIE with several players): a prepared fade-in is no longer used up by the level load of another player, or by a level load that failed, and `TransitionFX.ForceClear` works for all of them.
- `Async Load Transition Presets` fires `On Complete` when all references in the list are null, and skips null references.
- `Open Level With Transition` works in the `BeginPlay` of a level that has just been loaded, for example from a boot level. The transition was cancelled right away, and the level never opened.
- **Diamond, Triangle, Split, Sliding Door and Spiral cover the whole screen at every aspect ratio.** Their end point was a fixed number, or left the `Density` of the spiral out, so a completed fade-out left gaps on wide, narrow or upright screens. Share of the screen that 1.8.1 left uncovered: Diamond 3.1 % at 21:9 and 29.6 % at 32:9, Triangle 0.7 % and 17.7 %, Split 5.3 % at 32:9, Sliding Door 0.06 % at 32:9, Spiral 0.5 % at 4:3 and 53 % at 9:16. The end point now follows the shape of the screen; at 16:9 the effects look as before. `DA_Widget_Diamond`, `DA_Widget_Split` and `DA_Widget_SlidingDoor` have the same fix. With a raised `Smoothness`, Sliding Door now also reaches the end, and *Reverse* + *Invert* with Spiral closes the center of the screen. The materials were edited in place and saved with UE 5.5; parameters and presets are unchanged, and the pixel shaders grow by 4 instructions at most (UE 5.8).

## [1.8.1] - 2026-12-21

### Changed

- Plugin version bumped to **1.8.1** (`TransitionFX.uplugin` `VersionName`); README (EN/JA) version badge updated to match.
- Dev tooling only: `build_m_swirl.py` drives Swirl's twist and zoom with `MF_ApplyInvert(Progress, Invert)` (see Fixed).

### Fixed

- **Swirl with `Invert` no longer cuts at the end.** `Invert` flipped Swirl's mask, but the twist and zoom still followed `Progress`. A *Forward* + *Invert* transition (a fade-in) therefore ended on the fully twisted picture and cut to the undistorted scene in one frame when the effect was removed, and *Reverse* + *Invert* started with the same cut. With `Invert` on, the twist and zoom now run on `1 - Progress`, as Pixelate's pixel size already does: the picture untwists while it is revealed and the transition ends on the undistorted scene. Without `Invert`, Swirl renders as in 1.8.0, and its parameters and shader instruction count are unchanged. Only `M_Transition_Swirl` changed (rebuilt and saved with UE 5.5). Rendered in UE 5.8: with `Invert` the frame at `Progress` 1 is identical to the scene, the mask is the exact complement of the non-inverted one, and without `Invert` the frames match 1.8.0.

## [1.8.0] - 2026-12-22

### Added

- **UE 5.9.** The plugin is now also built and released for UE 5.9 (UE 5.5–5.9). With UE 5.9.0 both modules compile without warnings, every bundled asset loads, and a Windows cook (SM5 and SM6) includes all 57 materials. Linux builds were checked with UE 5.5 and 5.8; UE 5.9 on Linux has not been checked yet.
- **Widget-layer variants for 6 more effects (total 20)** — `DA_Widget_Box`, `DA_Widget_Split`, `DA_Widget_Fan`, `DA_Widget_Tiles`, `DA_Widget_CrossWipe` and `DA_Widget_TVSwitchOff`, with their `Materials/Widget/M_Widget_*` masters and `MI_Widget_*` instances. Generated by `build_widget_material.py` like the first 14: the SDF logic and the `Progress` / `Invert` / `FadeColor` contract are unchanged, and the PostProcess instances' parameter overrides are copied to the widget instances. All 6 are registered in the `L_ShowCase` sample level and in `WBP_WidgetLayerSample`'s preset list (now 21).
- **New effect: Equalizer** — LED equalizer bars bounce to their own rhythm while the overall level rises, and the gaps between bars and segments close at the end to cover the screen. It comes as a preset (`DA_Equalizer`, **Linear** easing so the beat stays even), a material instance (`MI_Transition_Equalizer`) and a master material (`M_Transition_Equalizer`) with `Progress` / `Invert` / `FadeColor` and `Bars` (18), `Segments` (14), `Tempo` (4, average bounces per transition), `Bounce` (0.42), `BarGap` (0.26), `SegmentGap` (0.28) and `CloseStart` (0.82, when the gaps start closing). Unlike the other effects the bars move up and down, so a pixel can be covered and then uncovered again during the transition; `Progress` 0 is still fully clear and 1 fully covered. PostProcess only (no widget-layer variant yet). Registered in `L_ShowCase`. Rendered in UE 5.8, the mask matches the numpy prototype: every lit segment is identical, differences are only on antialiased edges.
- **New effect: Heart Iris** — a heart-shaped iris closes on the center of the screen and gives one heartbeat on the way (around `Progress` 0.5–0.7). Preset `DA_HeartIris`, material instance `MI_Transition_HeartIris` and master `M_Transition_HeartIris` with `Progress` / `Invert` / `FadeColor`, `Beat` (0.3, how much the heart swells during the heartbeat; 0 makes it a plain iris that only closes) and `Smoothness`. The heart is an exact signed-distance shape, and its starting size follows the screen's corner distance, so every aspect ratio starts fully clear.
- **New effect: Chevron** — stacked chevron (`>`) bands sweep across the screen; each band fills from its trailing edge and the bands behind start first. Preset `DA_Chevron`, `MI_Transition_Chevron` and `M_Transition_Chevron` with `Pitch` (0.2, band width in screen heights), `Slope` (1.1, arrow bend), `Stagger` (2.2), `Angle` (0 = left to right, degrees) and `Smoothness`. The edges between bands are antialiased too.
- **New effect: Swirl** — the picture twists and is pulled into a vortex while a dark hole opens in the middle and the rest fades out. It is the first distortion effect besides Pixelate: it zooms into the scene (`Dive`) instead of out, so it never reads outside the screen. Preset `DA_Swirl`, `MI_Transition_Swirl` and `M_Transition_Swirl` with `Twist` (1.11 turns at the center), `Dive` (0.45), `Hole` (1.15, hole radius at the end relative to the screen corner), `FadeStart` (0.55) and `Smoothness`. Because it resamples the scene it is PostProcess only by design, like Pixelate.
- Heart Iris, Chevron and Swirl are registered in `L_ShowCase` (58 presets with wave 3) and use Linear easing like Iris. Rendered in UE 5.8, their masks — and Swirl's twisted picture over a test image — match numpy implementations of the same formulas; `Progress` 0 is fully clear and 1 fully covered, also with `Invert`.

### Changed

- Plugin version bumped to **1.8.0** (`TransitionFX.uplugin` `VersionName`); README (EN/JA) version badge updated to match.
- Effects keep their dynamic material instance while they wait in the effect pool, so a transition with the same material as the pooled effect's last one reuses it (its parameter overrides are cleared) instead of creating a new one. The PostProcess volume is still destroyed in `Cleanup`, because the subsystem drops effects that do not fit in the pool (or all of them with `MaxPoolSizePerEffectClass=0`) and a kept volume would stay behind in the world. C++ subclasses of the built-in effects: `DynamicMaterial` is no longer null after `Cleanup`. `UPostProcessTransitionEffect` creates its material with the effect as Outer, like `UWidgetTransitionEffect` (before, it was created in the transient package).
- *Quick Fade To Black* / *Quick Fade From Black* reuse one transient preset instead of creating a `UTransitionPreset` on every call. The fade itself is unchanged.
- C++: `ETransitionMode` is declared in `TransitionFXTypes.h` (it was in `TransitionManagerSubsystem.h`, which still provides it). `TransitionSequence.h` no longer includes `TransitionManagerSubsystem.h`; code that used the subsystem through that include must include `TransitionManagerSubsystem.h` itself.
- C++: the easing math is `TransitionFXEasing::Apply` in the new `TransitionFXEasing.h`; the subsystem and the editor preview call it directly, and `UTransitionBlueprintLibrary::ApplyEasing` wraps it with the same results.
- C++: `TransitionFXMaterialUtils` adds `AcquireTransitionMID` (create or reuse the effect's dynamic material, reject materials without `Progress`) and `SetInvert`, which both built-in effects now use. Custom effects can use them too.
- Build: the runtime module no longer depends on `InputCore`, `UMG`, `RenderCore` and `Projects`, and the editor module no longer on `RHI` and `Projects`; none of them was used. A game module that used `UMG` or `InputCore` only through TransitionFX's public dependencies must now list them in its own `Build.cs`.
- Internal, no behavior change: `StartTransition` is split into `AcquireEffect` / `SetupEffect` / `ReleaseEffect` / `PlayTransitionSound`, and the latent actions share a base class and one setup path.
- README (EN/JA), Quick Start (EN/JP), FAQ (EN/JP), Roadmap (EN/JP), the ShowCase and Widget Layer Sample pages and `Plugins/TransitionFX/AGENTS.md` list the 20 widget-layer effects. The Roadmap lists the third widget-layer wave and the four new effects under Shipped.
- The effect count is 37 instead of 33 in the plugin description (`TransitionFX.uplugin`), README (EN/JA), the plugin's `AGENTS.md`, the Preview Tool manual and the ShowCase level document; their effect lists include Equalizer, Heart Iris, Chevron and Swirl, and README (EN/JA) shows their previews. Swirl joins Pixelate and Slice in the "not available on the widget layer" notes (README, `AGENTS.md`, Roadmap, FAQ).
- Sample project / dev tooling only: `build_m_equalizer.py` builds the Equalizer master. `build_effect_assets.py` gives `DA_Equalizer` Linear easing. The new `render_effect_mask.py` draws a master's mask at given `Progress` values in UE 5.8 (a temporary unsaved copy with the mask wired to Emissive), for checking new effects and making README previews.
- Sample project / dev tooling only: `build_widget_material.py` follows a Named Reroute from the final Lerp to the scene colour. Box Roll, Orbit Rings, Ripple Rings, Spiral Tiles and Stripe Cascade were rejected as "Lerp A/B swapped" before; they can now be converted (not shipped yet).
- Dev tooling only: `build_m_heartiris.py`, `build_m_chevron.py` and `build_m_swirl.py` build the three new masters. `tfx_material_graph.py`: `finish(scene_uv=...)` wires SceneTexture's UVs for distortion effects, `screen_coords(aspect=..., maxr=...)` can also declare the screen aspect ratio (or skip `maxR`), and `decl(out=...)` declares a node's second output. `render_effect_mask.py`: `TFX_BACKDROP` draws the whole effect over an image instead of the mask (SceneTexture replaced by the image, its UV wiring kept, so distortions show) for README previews and for checking distortion effects, and each call uses a fresh temporary copy so one run can render an effect several times.

### Fixed

- The latent nodes *Play Transition And Wait*, *Play Transition And Wait With Duration*, *Play Random Transition And Wait* and *Open Level With Transition And Wait* no longer crash when they run in a world without a GameInstance (for example an Editor Utility Widget in the editor world). They log a warning and finish without playing. *Play Sequence And Wait* already finished in that case and now logs the same warning.

## [1.7.1] - 2026-11-25

### Changed

- Plugin version bumped to **1.7.1** (`TransitionFX.uplugin` `VersionName`); README (EN/JA) version badge updated to match.
- **Spiral Tiles closes in the center.** Two arms, from the top-left and the bottom-right corner, now run the spiral at the same time (180-degree rotational symmetry), so every lap is closed from both ends and the effect ends on the two center tiles. In 1.7.0 a single arm filled the last lap — the 8 × 1 center row of the 16 × 9 grid — from left to right and ended right of the center. The new `Arms` parameter (default 2) selects one or two arms. `Tail` defaults to 0.03 instead of 0.07, so each tile pops in faster, and `DA_SpiralTiles` uses **Sine In** easing instead of Linear, so the spiral speeds up toward the center. For the 1.7.0 motion, set `Arms` to 1 and `Tail` to 0.07 in a material instance and use Linear easing in a copy of the preset. Rendered in UE 5.8, the new order matches the numpy prototype (covered area within 0.05 %). README (EN/JA): Spiral Tiles description and preview updated.
- The Ripple Rings, Orbit Rings and Spiral Tiles master materials use the **Unlit** shading model, like the other masters (they were Default Lit in 1.7.0). Post Process materials render the same either way. Shader instruction counts and parameters do not change.
- Sample project / dev tooling only: `build_m_spiraltiles.py` builds the two-arm order and the `Arms` parameter. `build_effect_assets.py` sets the preset easing per effect (`EASING`) instead of always copying `DA_Iris`. `tfx_material_graph.py`, `build_m_stripecascade.py` and `build_m_boxroll.py` create new masters as Unlit.

## [1.7.0] - 2026-11-21

### Added

- **Editor validation for presets and sequences.** `UTransitionPreset` and `UTransitionSequence` implement `IsDataValid`, so **Asset Actions > Validate Assets** (and validation on save) reports problems before you play them. Preset errors: no Effect Class, no Transition Material, a material without the `Progress` scalar parameter, and a material whose domain the built-in effect class cannot render (`WidgetTransitionEffect` needs a User Interface material, `PostProcessTransitionEffect` a Post Process material; custom effect classes are not checked). Preset warnings: a material without `Invert` (inverted playback has no effect), `bOverrideTransitionColor` on a material without `FadeColor`, and `Custom` easing without a Progress Curve. Sequence errors: entries with no preset or with a preset that has no material or effect class (playback skips them); a sequence with no entries is a warning. All bundled presets and `DA_SequenceSamples` validate without errors or warnings. README, Quick Start Guide and FAQ (EN/JA) mention the check.
- Blueprint pins of type `TransitionPreset` / `TransitionSequence` (for example **Preset** on *Play Transition And Wait*) now list the bundled presets even while the Content Browser's **Show Plugin Content** setting is off, through a TransitionFX pin widget whose asset picker always includes plugin content. The **Preset** of Transition Sequence entries and **Transition Material** in presets do the same (`ForceShowPluginContent`).
- **Agent guide shipped with the plugin.** `Plugins/TransitionFX/AGENTS.md` describes the public Blueprint/C++ API, the bundled `DA_*` / `DA_Widget_*` presets, common patterns (fade out/in, `bHoldAtMax` loading screens, level changes, shader warmup, sequences), a troubleshooting table, and the rules an AI coding agent should follow when wiring TransitionFX into a user's project. `Plugins/TransitionFX/CLAUDE.md` imports it for Claude Code; Codex, Cursor, Copilot, Gemini CLI and others read `AGENTS.md` directly. The file travels with the plugin, so Fab and manual installs get it; both files are listed in `Config/FilterPlugin.ini`, because `RunUAT BuildPlugin` leaves out files at the plugin root that the filter does not name.
- `docs/AI_AGENT_GUIDE_EN.md` / `docs/AI_AGENT_GUIDE_JP.md`: how users point their agent at the guide, including the engine-level (Fab launcher) install where the plugin sits outside the project, with a snippet to paste into their own `AGENTS.md` / `CLAUDE.md`. Linked from both READMEs.
- **Linux support.** Both plugin modules list `Linux` next to `Win64` in `PlatformAllowList`, so the plugin is built for Linux (Vulkan). The runtime module compiles with UE 5.5 and 5.8, and a packaged Linux build cross-compiled from Windows plays every bundled preset, Quick Fade, a sequence and level transitions. Linux is less tested than Win64, and the Unreal Editor on Linux has not been tested.
- **Three new effects: Ripple Rings, Orbit Rings and Spiral Tiles** (33 built-in effects). Each comes as a preset (`DA_RippleRings`, `DA_OrbitRings`, `DA_SpiralTiles`), a material instance (`MI_Transition_*`) and a master material (`M_Transition_*`), and uses `Progress` / `Invert` / `FadeColor` like every other effect. They are PostProcess effects; there are no widget-layer variants yet.
  - **Ripple Rings** — concentric rings appear one after another from the center and grow thicker until they merge. `RingCount` (default 8) is the number of rings from the center to a screen corner, `Stagger` (1.4) delays the outer rings, and `Smoothness` (0) widens the edge into a gradient; at 0 the edge is a 2-pixel anti-aliased line.
  - **Orbit Rings** — each concentric ring is filled by its own clock-style sweep. Neighboring rings turn in opposite directions and start at different angles. `RingCount` (6) and `Stagger` (1.0) work as in Ripple Rings, and `Gap` (0.35) is the space left between rings until their sweep finishes.
  - **Spiral Tiles** — tiles pop in along a rectangular spiral from the top-left corner, clockwise toward the center. `Columns` (16) and `Rows` (9) set the grid, and `Tail` (0.07) is the share of the spiral that is growing at the same time. Tiles are square when `Columns` : `Rows` matches the screen's aspect ratio.
  - All three are registered in the `L_ShowCase` sample level (now 48 presets) and have previews in the README (EN/JA) Built-in Effects table.

### Changed

- Plugin version bumped to **1.7.0** (`TransitionFX.uplugin` `VersionName`); README (EN/JA) version badge updated to match.
- README (EN/JA), the plugin's `AGENTS.md` and the sample project's `CLAUDE.md`: platform support is Win64 and Linux instead of Win64 only; the README platform badge reads `Win64 | Linux`.
- README (EN/JA): the Platform badge links to `TransitionFX.uplugin` instead of the Fab listing and drops the Windows logo, and the Sponsor badge uses `style=flat` like the other badges.
- Roadmap (EN/JA): the three new effects and Linux support are listed as shipped in 1.7.0.
- **`Effect Class` now defaults to `PostProcessTransitionEffect`.** New presets — from the **Transition Preset** Content Browser entry, the generic Data Asset dialog, or `NewObject` in C++/Blueprint — no longer start with no effect class, which `StartTransition` rejects. Presets saved by earlier versions with `Effect Class` left unset also load as `PostProcessTransitionEffect`, because an unset value was not stored in the asset; presets that chose a class keep it, and a class cleared from now on stays cleared. README, Quick Start Guide, FAQ and API Reference (EN/JA) note the default.
- **Master material cleanup** — Removed nodes that no longer contributed to the output: 24 in `M_Transition_Split`, 3 in `M_Transition_CrossWipe`, and unused `AspectRaito` reroute declarations in 12 PostProcess masters and 7 `M_Widget_*` masters. `MF_StripePos` no longer exposes duplicate `Direction` / `Delay` inputs. Masters that still used the `Default Lit` shading model (Box Roll, Fade, Polka Dots, Slice, Stripe Cascade, TV Switch Off and Texture Mask, plus the Fade, Polka Dots and Texture Mask widget masters) now use `Unlit`, like the rest; PostProcess and UI materials are always rendered unlit, so this is cosmetic. Shader instruction counts and parameter lists are unchanged, so these effects look the same.
- `T_Circle_SDF` (the default mask of Texture Mask) is no longer streamed, so a transition never samples a low-resolution mip while the full texture is still streaming in.
- `Plugins/DevMaterialTools/Tools/cleanup_material_graphs.py` (sample project / dev tooling only) — removes unreachable nodes from the master materials and material functions and normalizes shading model and blend mode. It only saves a material when its shader statistics and parameter names are unchanged after the edit. The Stripe Cascade builders (`build_m_stripecascade.py`, `build_mf_stripepos.py`) now repeat the graph clear until it is empty and check the node count, because a single clear call had left 11 stale nodes in the material and 9 in the function. These tools also run in UE 5.5 (where the plugin content is authored) and scan the plugin content into the Asset Registry themselves, since the editor module no longer does so at startup.
- Sample project only: the root `CLAUDE.md` now states that it covers plugin development and points usage questions to the plugin's `AGENTS.md`.
- README (EN/JA): the effect, easing, invert, sequence and widget-layer previews are animated WebP instead of GIF, and the header image is WebP instead of PNG, so the README images take 3.4 MB instead of 35.2 MB. `.gitattributes` stores `.webp` files as regular binary blobs, like `.gif`.
- The effect count is 33 instead of 30 in the plugin description (`TransitionFX.uplugin`), README (EN/JA), the plugin's `AGENTS.md`, the Preview Tool manual and the ShowCase level document; their effect lists include the three new effects.
- Sample project / dev tooling only: `build_m_rings.py` (Ripple Rings, Orbit Rings) and `build_m_spiraltiles.py` build the new master materials, on top of the shared graph helper `tfx_material_graph.py`. `build_effect_assets.py` creates the material instance and preset for a master (`TFX_EFFECTS` selects which). `register_widget_presets.py` registers the presets named in `TFX_PRESETS` instead of the `DA_Widget_*` presets, and now scans the plugin content itself, since the editor module no longer does so at startup.

### Fixed

- **Quick Fade and level transitions without a preset did nothing in packaged builds** of projects that list their maps to cook (or request specific content in another way, which the engine's default plugins already do in UE 5.8). `DA_FadeToBlack` and the fallback material `M_Transition_Fade` are loaded by path at runtime, so the cooker left them out unless a cooked asset referenced them. In the packaged game, **Quick Fade To Black** / **Quick Fade From Black** then logged "Invalid Preset or Material is missing!" and showed nothing, and **Open Level With Transition** with no preset changed the level without a fade. PIE was not affected. The editor module now adds both assets to every cook (4 packages: the preset, its material instance, the master material and `MF_ApplyInvert`). It does this without counting as an explicit cook request, so projects that list no maps still cook all of their content. Earlier versions can work around it by adding `/TransitionFX/Data` to **Project Settings > Packaging > Additional Asset Directories to Cook**, or by referencing `DA_FadeToBlack` from any cooked asset.
- FAQ (EN/JP): a material without the `Progress` parameter logs an error, not a warning.
- The editor module no longer turns the Content Browser's **Show Plugin Content** setting back on at every editor start. The setting is saved in your per-user editor settings and shared by all of your projects, so turning it off never lasted while a project with TransitionFX was opened. The module also no longer forces a synchronous rescan of the plugin's content at startup; the Asset Registry already scans it. Asset pickers outside TransitionFX follow the setting again — see the FAQ if a `TransitionPreset` variable of your own does not list the bundled presets.
- **Stripe Cascade's `Smoothness` parameter had no effect.** It was listed as adjustable in 1.4.0, but the edge had been switched to a fixed analytic anti-aliasing width, so the parameter was left unconnected. `Smoothness` now sets the edge width in screen UV units along the wipe direction. The default `0` keeps the previous 2-pixel anti-aliased edge, and larger values (for example `0.02`–`0.06`) give a soft gradient edge. The edge travels a little further with the extra width, so `Progress` 0 still shows the whole scene and `Progress` 1 still covers the whole screen for any `Smoothness`.
- `M_Transition_TVSwitchOff` used the `Alpha Holdout` blend mode instead of `Opaque` like the other masters. Without Substrate the output is unchanged, because PostProcess materials ignore the blend mode unless *Output Alpha* is enabled; it now compiles 2 fewer shader permutations and has the same vertex shader and sampler count as the other masters. With Substrate enabled, the engine's PostProcess shader outputs black for `Alpha Holdout` materials, so the effect would have rendered as a black screen.

## [1.6.1] - 2026-10-21

### Fixed

- **Plugin content could not be loaded in Unreal Engine 5.5 and 5.6.** Since 1.4.0, 59 of the plugin's 150 assets had been saved by UE 5.8, the sample project's engine, and an older engine refuses packages saved by a newer one. Affected were every widget-layer asset (`DA_Widget_*`, `M_Widget_*`, `MI_Widget_*`), Box Roll and Stripe Cascade, `M_Transition_Pixelate`, `DA_LinearWipe`, `DA_SequenceSamples`, and `MF_CorrectAspectRatio` / `MF_GetMaxScreenRadius`. Most effects use those two material functions, so most transitions failed to compile in UE 5.5 and 5.6. All plugin assets are now saved by UE 5.5 and load in UE 5.5 through 5.8. Compared with 1.6.0 in UE 5.8, every preset, material instance and material keeps the same values, parameters and shader instruction counts. The only difference is that Stripe Cascade's material graph lost 11 unconnected nodes, including an unused `Smoothness` parameter that never had an effect.

### Changed

- Plugin version bumped to **1.6.1** (`TransitionFX.uplugin` `VersionName`); README (EN/JA) version badge updated to match.
- The release workflow now fails if any plugin asset was saved in a format UE 5.5 cannot load (`Plugins/DevMaterialTools/Tools/check_plugin_asset_versions.py`).
- Sample project / dev tooling only: the DevMaterialTools material builders run in UE 5.5 as well. Plugin content is now authored in a UE 5.5 project. DevMaterialTools adds `get_material_expressions` / `get_material_function_expressions`, which `MaterialEditingLibrary` provides only from UE 5.6. The Stripe Cascade builders create their assets when missing. New tools: `dump_plugin_assets.py` and `compare_plugin_dumps.py` record and compare asset contents across engine versions, `restore_from_dump.py` writes recorded values back, and `ue55_reapply_renames.py` redoes the 1.4.0 renames on the 5.5-saved versions.

## [1.6.0] - 2026-10-18

### Added

- **Widget-layer variants for 6 more effects (total 14)** — `DA_Widget_Diamond`, `DA_Widget_SlidingDoor`, `DA_Widget_CornerWipe`, `DA_Widget_PolkaDots`, `DA_Widget_RandomTiles` and `DA_Widget_Hexagon`, with their `Materials/Widget/M_Widget_*` masters and `MI_Widget_*` instances. Generated by `build_widget_material.py` exactly like the first 8: the SDF logic and the `Progress` / `Invert` / `FadeColor` contract are unchanged, and the PostProcess instances' parameter overrides are copied to the widget instances. All 6 are registered in the `L_ShowCase` sample level (now 45 presets) and in `WBP_WidgetLayerSample`'s preset list (now 15).
- `Plugins/DevMaterialTools/Tools/update_widget_layer_sample_presets.py` (sample project / dev tooling only) — refreshes only `WBP_WidgetLayerSample`'s `WidgetPresets` / `PostProcessPresets` lists, instead of deleting and rebuilding the widget and level with `build_widget_layer_sample.py`.

### Changed

- Plugin version bumped to **1.6.0** (`TransitionFX.uplugin` `VersionName`); README (EN/JA) version badge updated to match.
- README (EN/JA): Widget-Layer Variants table and roadmap entry updated for the 14 effects.
- README (EN/JA) refreshed against the current code: version badge `1.5.0`; Sample Project section lists `L_ShowCase` (45 presets), `L_WidgetLayerSample` and `DA_SequenceSamples`, and its requirement is now Unreal Engine 5.8 (the plugin itself still supports 5.5+); manual installation explains copying `Plugins/TransitionFX` from the sample ZIP (source-only, compiled on first launch); presets and sequences are created from the dedicated **Transition Preset** / **Transition Sequence** Content Browser entries; the Quick Start property list adds Transition Color, Easing Type and Widget ZOrder and notes that Progress Curve is used only with `Custom` easing and Priority only by PostProcess effects; the easing note names the `Progress Curve` slot (was `Transition Curve`); the API Reference section covers the Blueprint nodes plus `StartTransition`, `ReleaseHold`, `InvertTransition`, progress thresholds and `ForceClear`, and links the full API reference; the editor Preview Tool is listed under Features; Slice is documented as unavailable on the widget layer. JA only: added the missing Sponsor badge, Sequence Playback feature entry and YouTube link, and fixed the garbled platform line.
- Quick Start Guide (EN/JP) refreshed: presets are created from the **Transition Preset** Content Browser entry; the settings tables recommend the `MI_Transition_*` instances the bundled presets use and add Transition Color and Widget ZOrder (Priority is noted as PostProcess-only); the color section covers the per-preset `Transition Color` alongside call-site `FadeColor` overrides; new short sections on covering UMG/Slate UI with `DA_Widget_*` presets and on `Play Sequence And Wait`; the preview tool note states it is PostProcess-only; the missing-`Progress` message is described as an error log (was "warning"); the sequence delegates are mentioned next to the 5 transition delegates; and bold markup that GitHub did not render (e.g. `**Important:**In`) is fixed.
- **A completed Fade Out now keeps covering the screen.** A transition that ends with the screen covered — `Forward` without Invert, or `Reverse` with Invert — no longer removes its effect when it completes. The effect stays at full coverage, with input still blocked when `bAutoBlockInput` is set and the transition sound left to finish. It is removed by the next `StartTransition` (replaced in the same frame), resumed by `ReverseTransition` / `InvertTransition`, or removed by `StopTransition` / `ForceClear` and on level travel. Transitions that end revealed (`Reverse`, or `Forward` with Invert) still stop and clean up automatically, and a sequence whose last step ends covered keeps covering after `OnSequenceCompleted`. `IsTransitionPlaying` returns false once a transition has completed, as before. If you relied on the screen coming back on its own after a Fade Out, call `StopTransition` (or fade back in) instead.
- API Reference (EN/JP) refreshed: new *When the Effect Is Removed* section; `Start Transition`, `Stop Transition`, `Release Hold`, `Reverse Transition` / `Invert Transition`, `Is Transition Playing`, `Is Current Transition Finished`, the Quick Fade nodes and the loading-screen workflow describe the covering behavior (fading back in now uses `ReverseTransition` / `InvertTransition` from the hold); `Get Current Progress` is documented as the value before easing; progress thresholds stay registered until cleared (each transition re-arms them); `Force Clear` also cancels sequences; the introduction lists the sequence asset, Blueprint library and settings classes; the parameter-override example uses a real parameter (`SplitCount`) instead of the nonexistent `Intensity` and notes the unknown-parameter warning and the per-preset `TransitionColor`. README, Quick Start and FAQ (EN/JP) updated to match; the FAQ's widget-layer preset list now points to the 14-effect table.
- README (EN/JA) aligned with the shipped plugin and sample project: Version badge updated to 1.5.0; platform support stated as Win64 only (both modules use `PlatformAllowList`); the PostProcess pipeline requirement scoped to PostProcess presets; sample project requirements updated to UE 5.8 (the plugin itself still supports 5.5+); manual installation now points to `Plugins/TransitionFX` in the Releases ZIP and notes that it is source-only; the easing table shows editor display names alongside enum values and the `Progress Curve` slot name is corrected; `Priority` documented as PostProcess-only; Slice listed as unavailable on the widget layer alongside Pixelate.
- README (EN/JA) gaps filled: Documentation index, a level-transition step in Quick Start, `bOverrideTransitionColor` / `TransitionColor` in the preset properties, the dedicated `Transition Preset` / `Transition Sequence` Content Browser entries, a complete table of the Blueprint-callable API (including `ReleaseHold`, `InvertTransition`, `ForceClear` and the `TransitionFX.ForceClear` console command), sequence limitations (`bHoldAtMax` unavailable, ignored during a pending level transition), both sample levels, and a Support & Contributing section.
- Roadmap moved from the READMEs to `docs/ROADMAP_EN.md` / `docs/ROADMAP_JP.md`, split into Planned and Shipped (with the release each item shipped in). The READMEs keep a short summary and a link.
- README (JA): section headings unified into Japanese, and the Sponsor badge and sample-video link that only the English README had were added.
- `CLAUDE.md` setup steps updated to the sample project's UE 5.8 requirement.

### Fixed

- Fixed the scene being exposed right after every Fade Out. Since Forward transitions were made to auto-stop on completion, the effect was removed the moment a fade-out finished: the documented *Fade Out → processing → Fade In* pattern flashed the scene in between, `QuickFadeToBlack` snapped back from black, releasing a held fade-out showed the scene without a fade-in, and `OpenLevelWithTransition` / `OpenLevelWithTransitionAndWait` rendered the old level unfaded while the next level loaded. See the covering behavior under *Changed*.
- Fixed a transition started (or reversed) from an `OnTransitionCompleted` handler being stopped immediately: the subsystem's end-of-transition cleanup ran after the broadcast and tore down whatever the handler had just started, which also left a `Play Transition And Wait` called from the handler waiting forever. The cleanup now only applies when the completed transition is still the current one.
- Fixed `InvertTransition` briefly exposing the scene when called after the subsystem had ticked in that frame (for example from an `OnTransitionCompleted` handler): the flipped mask was rendered for one frame at the previous progress (1.0) before the restart progress was applied. The restart progress is now applied immediately.
- Fixed `Play Transition And Wait` (and the `With Duration` / `Random` variants) waiting forever when the transition was stopped before it completed (`StopTransition` / `ForceClear`) or failed to start (for example, a preset without a material). The node now stops waiting and fires **Completed**, like `Open Level With Transition And Wait` already did.
- Fixed a crash in `OpenLevelWithTransition` / `OpenLevelWithTransitionAndWait` when no preset was given and the default `DA_FadeToBlack` preset could not be loaded. When no playable preset is available — including a preset without a material, which previously left the level unopened — the level is now opened without a transition and an error is logged; `OpenLevelWithTransitionAndWait` still fires **Completed** before the level changes.
- Fixed a preset with no `EffectClass` playing silently: the transition ticked, blocked input and fired its events without rendering anything, and in a sequence the previous step's effect stayed on screen and was driven by the new step's progress. `StartTransition` now rejects such a preset with an error, like a preset without a material, and sequences skip entries whose preset has no material or effect class (with a warning), as they already did for null presets.
- Fixed a cancelled level transition staying pending. Stopping the fade-out of `OpenLevelWithTransition` before it completed (`StopTransition` / `ForceClear`), or replacing it with another transition, left the level change queued: the next transition to complete — any transition — opened the old level, `PlaySequence` was refused with "A level transition is pending", and the next level load played an unexpected fade-in. `OpenLevelWithTransitionAndWait` aborted correctly but still left that fade-in queued, and kept waiting (then opened the level) when its fade-out was replaced by another transition. Stopping or replacing the fade-out before it completes now cancels the level transition on both paths: the level is not opened, no fade-in is queued, and the latent node fires **Completed**. A fade-out that has already completed still opens its level and fades in as before. `ForceClear` now also cancels any pending level transition, including an auto-reverse fade-in prepared with `PrepareAutoReverseTransition`.
- README and Quick Start Guide (EN/JA): the `AsyncLoadTransitionPresets` C++ example used `CreateLambda`, which does not exist on the dynamic `FTransitionPreloadCompleteDelegate`, so it did not compile. It now binds a `UFUNCTION` with `BindDynamic`.
- README: the `PreloadTransitionPresets` note no longer claims dummy materials are rendered for a frame; it describes the temporary dynamic material instance the function actually creates.

### Removed

- Unused preview GIFs `docs/images/effect_heart_iris.gif` and `docs/images/effect_zoom_wipe.gif`, whose effects were removed from the plugin earlier.

## [1.5.0] - 2026-09-16

### Added

- **Widget-layer transitions (`UWidgetTransitionEffect`)** — A second `ITransitionEffect` implementation that renders the transition material on a full-viewport Slate `SImage` added through `UGameViewportClient::AddViewportWidgetContent`, so the transition also covers UMG/Slate UI layers that the PostProcess path cannot reach. The overlay is hit-test invisible (input blocking still goes through the existing CinematicMode path), is re-added on every `Initialize` so it survives level travel, and its dynamic material is outered to the effect object so it can be pooled across worlds. Presets gain a `WidgetZOrder` property (default `10000`); `Priority` remains PostProcess-only.
- **Widget-layer variants for 8 effects** — UI-domain, translucent copies of the PostProcess masters (`Materials/Widget/M_Widget_*` + `MI_Widget_*`) and matching presets `DA_Widget_Fade`, `DA_Widget_FadeToBlack`, `DA_Widget_Iris`, `DA_Widget_LinearWipe`, `DA_Widget_Dissolve`, `DA_Widget_RadialWipe`, `DA_Widget_CheckerBoard`, `DA_Widget_Blinds`, `DA_Widget_TextureMask`. The SDF logic and the `Progress` / `Invert` / `FadeColor` contract are unchanged; only the final `SceneTexture`/`Lerp` stage is replaced by `FadeColor → Emissive` and `mask → Opacity`. Effects that resample the scene (Pixelate) are not available on the widget layer; the remaining effects are planned for later releases. All 9 presets are registered in the `L_ShowCase` sample level. The editor **Transition Preview Panel is PostProcess-only**: it lists `Materials/Instances/MI_Transition_*` and renders them through a PostProcess volume, so the UI-domain `MI_Widget_*` materials are neither listed nor previewable there — verify widget-layer presets in PIE (`L_ShowCase` / `L_WidgetLayerSample`).
- `TransitionFXMaterialUtils::ApplyParameters` — shared scalar/vector/texture override logic used by both effect classes.
- **Widget-layer verification sample (sample project only)** — New `L_WidgetLayerSample` level and `WBP_WidgetLayerSample` widget: the right half of the screen is an opaque UMG panel, and the control bar plays each `DA_Widget_*` preset or its PostProcess counterpart (`Play Widget Layer` covers the panel, `Play PostProcess` leaves it visible). Driven by two small C++ classes in the sample project's `TransitionFX_Dev` module (`UWidgetLayerSampleWidget`, `AWidgetLayerSampleActor`) and generated headlessly by `Plugins/DevMaterialTools/Tools/build_widget_layer_sample.py`. See `docs/WIDGET_LAYER_SAMPLE.md`.

### Changed

- Plugin version bumped to **1.5.0** (`TransitionFX.uplugin` `VersionName`).
- README (EN/JA): new *Widget-Layer Variants* section, Quick Start and Limitations updated for the widget path, roadmap item marked as shipped.
- Preview Tool manual, README (EN/JA) and FAQ (EN/JP): documented that the Transition Preview Panel cannot preview widget-layer (`MI_Widget_*`) materials.
- README (EN/JA): added preview GIFs — Stripe Cascade in the Built-in Effects table, a `DA_SequenceSamples` playback GIF in the Sequence section, and a side-by-side PostProcess vs widget-layer Iris comparison in the Widget-Layer Variants section.

## [1.4.0] - 2026-09-02

### Added

**Built-in Effects (+2, total 30)**
- **Stripe Cascade** — The screen is divided into stripes that wipe closed one after another with a staggered delay, cascading across the screen. Stripe count, direction (4-way), stagger delay, and edge softness are adjustable (`SplitCount`, `Direction`, `StripeDelay`, `Smoothness`). Adds the `DA_StripeCascade` preset, `M_Transition_StripeCascade` master material, `MI_Transition_StripeCascade` instance, the `MF_StripePos` material function, README (EN/JA) Built-in Effects table entries, and the `L_ShowCase` sample level entry.
- **Box Roll** — Boxes roll in from the right edge and stack up row by row until they cover the screen. Row count, roll speed, and per-column/per-row stagger are adjustable (`Rows`, `Speed`, `DTCol`, `DTRow`). Anti-aliasing is analytic (1.5 px from `ViewSize`), and the whole animation is driven by the standard `Progress` parameter. Adds the `DA_BoxRoll` preset, `M_Transition_BoxRoll` master material, `MI_Transition_BoxRoll` instance, the `MF_Rotate2D` / `MF_SdBox2D` / `MF_BoxDist` / `MF_RowDist` material functions, a showcase level entry, preview GIF, and README (EN/JA) Built-in Effects table entries.

Effect-count references were updated to 30 across the `.uplugin` description, the Preview Tool manual, and `docs/SHOWCASE_LEVEL.md`.

- **Project Settings page (`UTransitionFXSettings`)** — New developer settings class exposing plugin configuration under **Project Settings > Plugins > TransitionFX** (saved to `DefaultGame.ini`). This page is the future home for additional plugin-wide options.
- **Configurable effect pool size** — The per-effect-class pool cap (previously hardcoded at 3) is now exposed as `MaxPoolSizePerEffectClass` in the settings page. Set to 0 to disable pooling entirely.

### Changed

- Plugin version bumped to **1.4.0** (`TransitionFX.uplugin` `VersionName`).
- **Preview panel batch capture extracted into `FTransitionPreviewBatchCaptureDriver`** — The dev-tools batch GIF workflows (all-effects batch and per-easing batch, `TRANSITIONFX_DEV_TOOLS`) moved out of `STransitionPreviewPanel` into a dedicated driver that steers the panel through callbacks and advances on the capture engine's `OnWriteFinished`. The panel drops to ~725 lines and no longer contains any batch state. Editor-only, no behavior change.
- **Preview panel GIF capture extracted into `FTransitionPreviewGifCapture`** — The editor preview panel's single-GIF capture pipeline (fixed-step frame grabbing, save-path resolution, GIF encoding, notifications) moved out of `STransitionPreviewPanel` into a dedicated capture engine. The panel now decides the destination up front (batch modes pass an explicit path; interactive capture gets the save dialog) and the batch drivers advance via an `OnWriteFinished` delegate instead of being called from inside the capture finalizer. Editor-only, no behavior change.
- **Sequence playback extracted into `UTransitionSequencePlayer`** — The Phase 2 refactor planned since v1.2.0: sequence step/loop/delay logic moved out of `UTransitionManagerSubsystem` into a dedicated internal `UTransitionSequencePlayer` object (created lazily on first `PlaySequence` call). No public API change — `PlaySequence`, `StopSequence`, `IsSequencePlaying`, `GetCurrentSequenceStep`, and the sequence delegates remain on the subsystem and behave identically.
- Sample project build settings updated for Unreal Engine 5.8. `TransitionFX_Dev.Target.cs` and `TransitionFX_DevEditor.Target.cs` now use `DefaultBuildSettings = BuildSettingsVersion.V7` and `IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8`, clearing UBT's backward-compatibility `[Upgrade]` notices. The new defaults (strict MSVC inline conformance, `Precise` floating-point semantics for Editor targets, and undefined-identifier / return-type / dangling-reference / unreachable-code diagnostics promoted to errors) are accepted without overrides — both plugin modules rebuild warning-free under them. Note that these UBT values require Unreal Engine 5.7 or newer; the `TransitionFX` plugin itself is unaffected and still targets 5.5+. The sample project's `EngineAssociation` is now `5.8` accordingly, so project file generation and builds resolve to a UE 5.8 install (older engines' UBT cannot parse the V7 target settings).

### Fixed

- Fixed a misspelled function output on `MF_CorrectAspectRatio` and `MF_GetMaxScreenRadius`: `AspectRaito` is now `AspectRatio`. The 15 master materials that consume this output connect by pin, so they are unaffected; only the pin label shown in the material editor changes.
- Fixed a misspelled scalar parameter on `M_Transition_Pixelate`: `MaxResoluution` is now `MaxResolution`. The shipped `MI_Transition_Pixelate` instance and `DA_Pixelate` preset never overrode this parameter, so the built-in effect is unaffected. If your project overrides it by name — in a custom material instance or via `FTransitionParameters` — update the name to `MaxResolution`.
- Fixed a potential freeze / stack overflow when playing a looping sequence whose entries all have a null preset (e.g. a freshly created `UTransitionSequence` with `bLoop` enabled and presets not yet assigned). Null-preset entries are now skipped iteratively instead of recursively, and a sequence in which no entry is playable finishes immediately with a warning (broadcasting `OnSequenceCompleted`) instead of cycling forever. Also guarded sequence playback against the `Entries` array being emptied at runtime while a step delay is pending.

## [1.3.0] - 2026-07-19

### Added

**Built-in Effects (+2, total 28)**
- **Fan** — A pinwheel-style wipe where angular blades sweep out from the center and rotate to cover the screen, like an opening folding fan. Adds the `DA_Fan` preset, `M_Transition_Fan` master material, `MI_Transition_Fan` instance, preview GIF, and README (EN/JA) Built-in Effects table entry.
- **Slice** — The screen is cut into strips that slide off-screen in alternating directions with staggered timing. Slice count, direction, softness, and stagger are adjustable. Adds the `DA_Slice` preset, `M_Transition_Slice` master material, `MI_Transition_Slice` instance, preview GIF, and README (EN/JA) Built-in Effects table entry.

- **Transition Color per Preset** — `UTransitionPreset` now exposes a `bOverrideTransitionColor` toggle and a `TransitionColor` property. When enabled, the color is applied to the material's color parameter at the start of the transition (e.g., fade-to-white) without requiring a parameter override at the call site. An explicit color supplied via `FTransitionParameters` at the call site still takes precedence.
- `DA_SequenceSamples` — Sample `UTransitionSequence` data asset demonstrating the sequence system out of the box (`Content/Data/Sequence/`).

### Changed

- Changed the project's default map to an empty map to speed up editor and packaged startup.
- `SetParameters` now logs a warning (`LogTransitionFX`) when an override targets a scalar, vector, or texture parameter that the material does not expose, instead of silently ignoring it. This surfaces cases such as a color override having no visible effect because the material lacks that parameter.
- Bumped plugin `VersionName` in `TransitionFX.uplugin` to match the release version.
- Release ZIP no longer includes local development tooling configuration (`.claude/`).

### Fixed

- Fixed the transition color override having no effect. The material color parameter is named `FadeColor`, but `ColorParamName` was set to `Color`, so `SetVectorParameterValue` was silently ignored. This also affected `QuickFadeToBlack`/`QuickFadeFromBlack` and the new per-preset `TransitionColor`. Updated the constant and the documentation (FAQ, Quick Start, API Reference) to use `FadeColor`.
- Added a dedicated factory and asset type actions for `UTransitionSequence`. The asset now appears as a top-level "Transition Sequence" entry in the Content Browser right-click menu, matching the existing `Transition Preset` workflow. Previously, sequences could only be created via the generic `Miscellaneous → Data Asset` class picker.

---

## [1.2.0] - 2026-05-03

### Added

**Built-in Effects (+1, total 26)**
- **Diamond Band Wipe** — A dynamic transition where a diamond-shaped band expands from the center, splitting apart to reveal the underlying scene.

**Sequence System**
- `UTransitionSequence` data asset for chaining multiple transitions back-to-back.
- `PlaySequence` / `StopSequence` / `IsSequencePlaying` / `GetCurrentSequenceStep` API on `UTransitionManagerSubsystem`.
- `PlaySequenceAndWait` latent Blueprint node.
- `OnSequenceCompleted` and `OnSequenceStepChanged` delegates.

### Fixed

- Fixed a one-frame background flash between sequence steps caused by the previous step's PostProcessVolume being destroyed before the next step's effect was initialized. During a sequence, the effect now hot-swaps across steps and is only torn down when the full sequence completes.
- Fixed an issue where an incorrect material instance was set for DA_FadeToBlack.
- Refactoring to a more efficient node configuration for M_Transition_Diamond.

---

## [1.1.0] - 2026-04-09

### Added

**Built-in Effects (+3, total 25)**
- **Sliding Doors** — Two panels slide from opposite sides and meet at the center, like elevator or airlock doors
- **Dissolve** — Classic transition where the screen dissolves like mist or sand using procedural noise
- **Corner Wipe** — A directional wipe that starts from a specified corner and expands diagonally across the entire screen; origin corner (0–3) is dynamically selectable

**Material Functions**
- `MF_StarSDF` — Star signed-distance-field material function for star-shaped effects

**Event System**
- `OnTransitionProgressChanged` — Broadcasts the eased progress value (0.0 to 1.0) each tick while a transition is active
- `OnProgressThresholdReached` — Fires once when the eased progress crosses a registered threshold value

**C++ / Blueprint API**
- `AddProgressThreshold(float Threshold)` — Registers a progress threshold (0.0 to 1.0) for one-shot callback notification
- `ClearProgressThresholds()` — Removes all registered progress thresholds

### Changed

- Optimized FString allocation in `STransitionPreviewPanel` by reserving capacity before PascalCase-to-snake_case conversion loop

### Documentation

- Added UEFN (Unreal Editor for Fortnite) compatibility FAQ to README (EN/JP)
- Updated API Reference (EN/JP) with `OnTransitionProgressChanged`, `OnProgressThresholdReached`, `AddProgressThreshold`, and `ClearProgressThresholds`
- Updated Quick Start guides (EN/JP) with new event system documentation (5 delegates)
- Added effect preview GIFs for Dissolve, Sliding Doors, and Corner Wipe
- Added Corner Wipe to the Built-in Effects table in README (EN/JP)
- Marked "OnTransitionProgress Delegate" as completed in the Roadmap

---

## [1.0.0] - 2026-02-18

### Added

**Core System**
- `UTransitionManagerSubsystem` — GameInstance subsystem managing the full transition lifecycle
- `UTransitionPreset` — Data asset for configuring transition effects (duration, easing, audio, material, input blocking)
- `ITransitionEffect` — Interface for implementing custom transition effects
- `UPostProcessTransitionEffect` — Concrete post-process volume based transition effect
- `UTransitionBlueprintLibrary` — Blueprint function library with latent action support

**Built-in Transition Effects (22 effects)**
- Fade, Iris, Flower Iris, Diamond, Box
- Linear Wipe, Split, Wavy Curtain, Radial Wipe, Cross Wipe
- Tiles, Polka Dots, Blinds, Spiral, Random Tiles, Wind
- Texture Mask, TV Switch Off, Hexagon, Triangle, Checkerboard, Pixelate

**Easing System**
- Linear, Sine (In/Out/InOut), Cubic (In/Out/InOut), Expo (In/Out/InOut)
- Elastic Out, Bounce Out
- Custom FloatCurve support

**Blueprint API**
- `PlayTransitionAndWait` — Latent action node (Forward / Reverse exec pins)
- `PlayRandomTransitionAndWait` — Randomly selects a preset from an array
- `PlayTransitionAndWaitWithDuration` — Duration override at call site
- `QuickFadeToBlack` / `QuickFadeFromBlack` — Convenience single-node fades
- `InvertTransition` — Inverts the transition mask and replays forward
- `StopTransition`, `ForceClear`, `ReverseTransition`, `SetPlaySpeed`, `ReleaseHold`
- `IsAnyTransitionPlaying`, `IsTransitionPlaying`, `GetCurrentProgress`, `IsCurrentTransitionFinished`
- `PrepareAutoReverseTransition` — Pre-configures auto-reverse for the next level load without starting a transition
- `OpenLevelWithTransition`, `OpenLevelWithTransitionAndWait` — Level transition nodes with auto fade-in
- `ApplyEasing` — Pure math node for easing calculations

**C++ API**
- `StartTransition` with `FTransitionParameters` for runtime material parameter overrides
- `PreloadTransitionPresets` — Synchronous shader warmup to prevent first-frame hitching
- `AsyncLoadTransitionPresets` — Async asset loading with automatic shader warmup and completion callback
- `OpenLevelWithTransition` — Seamless level transitions with auto-reverse fade-in
- `InvertTransition` — Inverts the current transition mask and replays forward
- `ReleaseHold` — Releases held transitions for loading screen workflows
- `PrepareAutoReverseTransition` — Pre-configures auto-reverse for the next level load without starting a transition immediately
- `GetDefaultFadePreset` — Returns the cached default fade preset (`DA_FadeToBlack`)
- Object pooling for transition effect instances (capped at 3 per class)
- `TransitionFX.ForceClear` console command for emergency recovery

**Event System**
- `OnTransitionStarted` — Fired when transition begins
- `OnTransitionCompleted` — Fired when transition finishes
- `OnTransitionHoldStarted` — Fired when transition reaches max and holds

**Editor Module**
- `TransitionFXEditor` module — Editor extension for previewing and exporting transition effects
- `STransitionPreviewPanel` — Real-time preview panel with playback controls (play, pause, loop, reverse, speed adjustment)
- `TransitionPreviewViewport` — Dedicated viewport for effect preview rendering
- `FGifEncoder` — GIF89a encoder with LZW compression and median-cut color quantization
- `AssetTypeActions_TransitionPreset` — Content browser integration with custom icon and color
- `TransitionPresetFactory` — Asset factory for creating new transition presets
- Batch export for all effects and all easing types as GIF files
- Resolution options for capture (480×270, 640×360, 800×450)

**Other Features**
- Auto input blocking via `SetCinematicMode` during transitions
- Pause-aware ticking (`bTickWhenPaused`)
- Hold-at-max support for loading screen workflows
- Audio SFX synchronization with volume and pitch control
- Aspect ratio correction for all SDF-based effects
- Soft object reference support for on-demand asset loading

**Documentation**
- README in English and Japanese
- API Reference in English and Japanese (`API_Reference_EN.md`, `API_Reference_JP.md`)
- Quick Start Guide in English and Japanese (`QUICKSTART_EN.md`, `QUICKSTART_JP.md`)
- Performance rationale document (`PERFORMANCE_RATIONALE.md`)
- FAQ in English and Japanese (`FAQ_EN.md`, `FAQ_JP.md`)
- Contributing guidelines (`CONTRIBUTING.md`)
- Preview Tool Manual (`TransitionFX_PreviewTool_Manual.md`)
