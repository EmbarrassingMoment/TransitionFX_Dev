// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TransitionManagerSubsystem.h"
#include "Engine/LatentActionManager.h"
#include "TransitionFXTypes.h"
#include "TransitionBlueprintLibrary.generated.h"

class UCurveFloat;
class UTransitionSequence;

/**
 * Blueprint function library for transition effects.
 */
UCLASS()
class TRANSITIONFX_API UTransitionBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Plays a transition and waits for it to complete.
	 * Execution also continues if the transition is stopped before it completes
	 * (StopTransition / ForceClear) or fails to start (e.g. an invalid preset, or a world
	 * without a GameInstance such as an editor world).
	 *
	 * @param WorldContextObject The world context object.
	 * @param Preset The transition preset to use.
	 * @param Mode The transition mode (Forward or Reverse).
	 * @param PlaySpeed The speed multiplier for the transition.
	 * @param bInvert Whether to invert the transition mask.
	 * @param OverrideParams Optional parameters to override material properties.
	 * @param LatentInfo The latent action info.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (Latent, LatentInfo = "LatentInfo", WorldContext = "WorldContextObject", ExpandEnumAsExecs = "Mode", PlaySpeed = "1.0"))
	static void PlayTransitionAndWait(const UObject* WorldContextObject, UTransitionPreset* Preset, ETransitionMode Mode, float PlaySpeed, bool bInvert, FTransitionParameters OverrideParams, struct FLatentActionInfo LatentInfo);

	/**
	 * Picks a random preset from the list and plays it, waiting for completion.
	 *
	 * @param WorldContextObject The world context object.
	 * @param Presets List of presets to choose from.
	 * @param Mode The transition mode (Forward or Reverse).
	 * @param PlaySpeed The speed multiplier for the transition.
	 * @param bInvert Whether to invert the transition mask.
	 * @param OverrideParams Optional parameters to override material properties.
	 * @param LatentInfo The latent action info.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (Latent, LatentInfo = "LatentInfo", WorldContext = "WorldContextObject", ExpandEnumAsExecs = "Mode", PlaySpeed = "1.0"))
	static void PlayRandomTransitionAndWait(const UObject* WorldContextObject, const TArray<UTransitionPreset*>& Presets, ETransitionMode Mode, float PlaySpeed, bool bInvert, FTransitionParameters OverrideParams, struct FLatentActionInfo LatentInfo);

	/**
	 * Plays a transition with a specific duration and waits for it to complete.
	 * Execution also continues if the transition is stopped before it completes
	 * (StopTransition / ForceClear) or fails to start (e.g. an invalid preset, or a world
	 * without a GameInstance such as an editor world).
	 *
	 * @param WorldContextObject The world context object.
	 * @param Preset The transition preset to use.
	 * @param Mode The transition mode (Forward or Reverse).
	 * @param Duration The duration of the transition in seconds.
	 * @param bInvert Whether to invert the transition mask.
	 * @param OverrideParams Optional parameters to override material properties.
	 * @param LatentInfo The latent action info.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (Latent, LatentInfo = "LatentInfo", WorldContext = "WorldContextObject", ExpandEnumAsExecs = "Mode"))
	static void PlayTransitionAndWaitWithDuration(const UObject* WorldContextObject, UTransitionPreset* Preset, ETransitionMode Mode, float Duration, bool bInvert, FTransitionParameters OverrideParams, struct FLatentActionInfo LatentInfo);

	/**
	 * Returns true if any transition is currently playing.
	 *
	 * @param WorldContextObject The world context object.
	 */
	UFUNCTION(BlueprintPure, Category = "TransitionFX", meta = (WorldContext = "WorldContextObject"))
	static bool IsAnyTransitionPlaying(const UObject* WorldContextObject);

	/**
	 * Quickly fades the screen to black using a transient preset.
	 *
	 * @param WorldContextObject The world context object.
	 * @param Duration The duration of the fade.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (WorldContext = "WorldContextObject"))
	static void QuickFadeToBlack(const UObject* WorldContextObject, float Duration = 1.0f);

	/**
	 * Quickly fades the screen from black using a transient preset.
	 *
	 * @param WorldContextObject The world context object.
	 * @param Duration The duration of the fade.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (WorldContext = "WorldContextObject"))
	static void QuickFadeFromBlack(const UObject* WorldContextObject, float Duration = 1.0f);

	/**
	 * Handles the sequence of "Fade Out -> Open Level -> Fade In".
	 * Persists state across level transitions.
	 * A null Preset falls back to the default fade; if no playable preset is available,
	 * the level is opened without a transition and an error is logged.
	 * Stopping (StopTransition / ForceClear) or replacing (StartTransition) the fade-out
	 * before it completes cancels the level transition: the level is not opened and no
	 * fade-in plays on the next level load. A repeated call for the level that is already
	 * being opened is ignored.
	 *
	 * @param WorldContextObject The world context object.
	 * @param LevelName The name of the level to open.
	 * @param Preset The transition preset to use.
	 * @param Duration The duration of the transition (applies to both fade out and fade in).
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (WorldContext = "WorldContextObject"))
	static void OpenLevelWithTransition(const UObject* WorldContextObject, FName LevelName, UTransitionPreset* Preset, float Duration = 1.0f);

	/**
	 * Plays a transition, waits for it to complete (Fade Out), then opens the specified level.
	 * The new level will automatically play the reverse transition (Fade In).
	 * A null Preset falls back to the default fade; if no playable preset is available,
	 * the level is opened without a transition and an error is logged.
	 * The node finishes when the fade-out is over, just before the level is opened. The level
	 * also opens if the calling object is destroyed before that.
	 * If the fade-out is stopped (StopTransition / ForceClear) or replaced (StartTransition)
	 * before it completes, the level is not opened, no fade-in plays on the next level load,
	 * and the node finishes.
	 *
	 * @param WorldContextObject The world context object.
	 * @param LevelName The name of the level to open.
	 * @param Preset The transition preset to use.
	 * @param Duration The duration of the transition (applies to both fade out and fade in).
	 * @param LatentInfo The latent action info.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (Latent, LatentInfo = "LatentInfo", WorldContext = "WorldContextObject", Duration = "1.0"))
	static void OpenLevelWithTransitionAndWait(const UObject* WorldContextObject, FName LevelName, UTransitionPreset* Preset, float Duration, struct FLatentActionInfo LatentInfo);

	/**
	 * Plays a transition sequence and waits for it to complete.
	 * Execution also continues right away if the sequence is null or empty, or the world has
	 * no GameInstance (such as an editor world).
	 *
	 * @param WorldContextObject The world context object.
	 * @param Sequence The transition sequence to play.
	 * @param LatentInfo The latent action info.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX|Sequence",
		meta = (WorldContext = "WorldContextObject", Latent, LatentInfo = "LatentInfo", DisplayName = "Play Sequence And Wait"))
	static void PlaySequenceAndWait(const UObject* WorldContextObject, UTransitionSequence* Sequence, struct FLatentActionInfo LatentInfo);

	/**
	 * Applies an easing function to the given alpha value.
	 *
	 * @param Alpha The input alpha value (0.0 to 1.0).
	 * @param EasingType The easing type to apply.
	 * @param CustomCurve Optional custom curve to use if EasingType is Custom.
	 * @return The eased alpha value.
	 */
	UFUNCTION(BlueprintPure, Category = "TransitionFX|Math")
	static float ApplyEasing(float Alpha, ETransitionEasing EasingType, const UCurveFloat* CustomCurve = nullptr);

	/** Retrieves the TransitionManagerSubsystem from the world context. Returns nullptr on failure. */
	static UTransitionManagerSubsystem* GetTransitionManager(const UObject* WorldContextObject);
};
