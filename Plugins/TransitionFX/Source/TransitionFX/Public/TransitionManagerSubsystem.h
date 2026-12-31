// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TransitionPreset.h"
#include "ITransitionEffect.h"
#include "TransitionManagerSubsystem.generated.h"

/** Delegate broadcast when a transition begins playing. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTransitionStarted);

/** Delegate broadcast when a transition finishes (forward reaches 1.0 or reverse reaches 0.0). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTransitionCompleted);

/** Delegate broadcast when a transition enters the hold state at max progress. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTransitionHoldStarted);

/** Delegate broadcast each tick with the current eased progress value (0.0 to 1.0). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTransitionProgressChanged, float, Progress);

/** Delegate broadcast once when the eased progress crosses a registered threshold. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProgressThresholdReached, float, Threshold);

/** Delegate called when asynchronous preset preloading completes. */
DECLARE_DYNAMIC_DELEGATE(FTransitionPreloadCompleteDelegate);

/** Delegate broadcast when a sequence completes all of its entries (and loops, if any). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSequenceCompleted);

/** Delegate broadcast each time a sequence advances to a new entry (including the first). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSequenceStepChanged, int32, StepIndex);

class AHUD;
class APawn;
class APlayerController;
class UAudioComponent;
class UTransitionSequence;
class UTransitionSequencePlayer;

/** Pool for transition effects. */
USTRUCT()
struct FTransitionEffectPool
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<UObject>> Effects;
};

/**
 * Manager subsystem for transition effects.
 */
UCLASS()
class TRANSITIONFX_API UTransitionManagerSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	// FTickableGameObject Interface

	/** Updates active transition progress each frame. */
	virtual void Tick(float DeltaTime) override;

	/** Returns true when a transition is active or input is blocked. */
	virtual bool IsTickable() const override;

	/** Always true. Whether a transition plays while the game is paused is decided per preset, in Tick. */
	virtual bool IsTickableWhenPaused() const override;

	/** Returns the stat ID for profiling. */
	virtual TStatId GetStatId() const override;

	// USubsystem Interface

	/** Initializes the subsystem, and preloads default assets. */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Cleans up delegates, and the effect pool. */
	virtual void Deinitialize() override;

	/**
	 * Starts a transition with the given preset. A preset without a TransitionMaterial or
	 * EffectClass is rejected with an error and clears any active transition.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (PlaySpeed = "1.0"))
	void StartTransition(UTransitionPreset* Preset, ETransitionMode Mode = ETransitionMode::Forward, float PlaySpeed = 1.0f, bool bInvert = false, bool bHoldAtMax = false, FTransitionParameters OverrideParams = FTransitionParameters());

	/** Releases the hold at max progress, allowing the transition to complete. */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void ReleaseHold();

	/** Sets the playback speed multiplier. */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (PlaySpeed = "1.0"))
	void SetPlaySpeed(float PlaySpeed = 1.0f);

	/** Reverses the current transition. */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void ReverseTransition(bool bAutoStop = true);

	/** Inverts the current transition's mask and replays forward (0 to 1). */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void InvertTransition(bool bAutoComplete = true);

	/**
	 * Stops the current transition, or removes the effect that a completed transition
	 * left covering the screen. A running sequence is stopped as a whole, like StopSequence.
	 * Stopping the fade-out of a level transition before it completes cancels the level transition.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void StopTransition();

	/**
	 * Returns true if a transition is currently playing. A completed transition whose
	 * effect is kept covering the screen does not count as playing.
	 */
	UFUNCTION(BlueprintPure, Category = "TransitionFX")
	bool IsTransitionPlaying() const;

	/** Returns true if the current transition has finished its hold phase or completed. */
	UFUNCTION(BlueprintPure, Category = "TransitionFX")
	bool IsCurrentTransitionFinished() const;

	/** Returns the current progress of the transition (0.0 to 1.0). */
	UFUNCTION(BlueprintPure, Category = "TransitionFX")
	float GetCurrentProgress() const;

	/**
	 * Forcefully clears any active transition and resets input. Also cancels a pending
	 * level transition and any auto-reverse fade-in prepared for the next level load.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void ForceClear();

	/** Returns the default Fade preset (DA_FadeToBlack), loading it if necessary. */
	UTransitionPreset* GetDefaultFadePreset();

	/** Preloads a list of transition presets to warm up shaders. */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX|System")
	void PreloadTransitionPresets(const TArray<UTransitionPreset*>& Presets);

	/**
	 * Asynchronously loads a list of transition presets and warms up their shaders. Null references
	 * are skipped. OnComplete always fires once. The presets are not kept loaded afterwards: keep a
	 * reference to those you need.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX|System")
	void AsyncLoadTransitionPresets(const TArray<TSoftObjectPtr<UTransitionPreset>>& SoftPresets, FTransitionPreloadCompleteDelegate OnComplete);

	/**
	 * Handles the sequence of "Fade Out -> Open Level -> Fade In".
	 * Persists state across level transitions.
	 * A null Preset falls back to the default fade; if no playable preset is available,
	 * the level is opened without a transition and an error is logged.
	 * Stopping (StopTransition / ForceClear) or replacing (StartTransition) the fade-out
	 * before it completes cancels the level transition: the level is not opened and no
	 * fade-in plays on the next level load. ReverseTransition and InvertTransition do not
	 * cancel it. A repeated call for the level that is already being opened is ignored.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX", meta = (WorldContext = "WorldContextObject"))
	void OpenLevelWithTransition(const UObject* WorldContextObject, FName LevelName, UTransitionPreset* Preset, float Duration = 1.0f);

	/**
	 * Prepares the subsystem for an auto-reverse transition on the next level load.
	 * Does NOT start any transition immediately. Call it before opening a level yourself
	 * (Open Level, ServerTravel) behind a finished fade-out or a holding post-process transition,
	 * because neither of them stays on screen in the new level. (A holding widget-layer
	 * transition does.)
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void PrepareAutoReverseTransition(UTransitionPreset* Preset, float Duration = 1.0f);

	/**
	 * Registers a progress threshold. When the eased progress crosses this value,
	 * OnProgressThresholdReached is broadcast once. Thresholds are reset each time
	 * a new transition starts.
	 *
	 * @param Threshold A value between 0.0 and 1.0.
	 */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void AddProgressThreshold(float Threshold);

	/** Removes all registered progress thresholds. */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX")
	void ClearProgressThresholds();

	// --- Sequence API (playback logic lives in UTransitionSequencePlayer) ---

	/** Starts playing a transition sequence. Stops any currently playing sequence or transition. */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX|Sequence")
	void PlaySequence(UTransitionSequence* Sequence);

	/** Stops the currently playing sequence (if any) and the underlying transition. */
	UFUNCTION(BlueprintCallable, Category = "TransitionFX|Sequence")
	void StopSequence();

	/** Returns true if a sequence is currently playing. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "TransitionFX|Sequence")
	bool IsSequencePlaying() const;

	/** Returns the index of the currently playing entry, or -1 if no sequence is playing. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "TransitionFX|Sequence")
	int32 GetCurrentSequenceStep() const;

public:
	/** Triggered when a transition starts. */
	UPROPERTY(BlueprintAssignable, Category = "TransitionFX")
	FOnTransitionStarted OnTransitionStarted;

	/** Triggered when a transition completes. */
	UPROPERTY(BlueprintAssignable, Category = "TransitionFX")
	FOnTransitionCompleted OnTransitionCompleted;

	/** Triggered when a transition holds at max progress (1.0). */
	UPROPERTY(BlueprintAssignable, Category = "TransitionFX")
	FOnTransitionHoldStarted OnTransitionHoldStarted;

	/** Triggered each tick with the current eased progress (0.0 to 1.0). */
	UPROPERTY(BlueprintAssignable, Category = "TransitionFX")
	FOnTransitionProgressChanged OnTransitionProgressChanged;

	/** Triggered once when the eased progress crosses a registered threshold value. */
	UPROPERTY(BlueprintAssignable, Category = "TransitionFX")
	FOnProgressThresholdReached OnProgressThresholdReached;

	/** Broadcast when the entire sequence finishes (after all loops if bLoop is set). */
	UPROPERTY(BlueprintAssignable, Category = "TransitionFX|Sequence")
	FOnSequenceCompleted OnSequenceCompleted;

	/** Broadcast each time the sequence advances to a new entry (including the first). */
	UPROPERTY(BlueprintAssignable, Category = "TransitionFX|Sequence")
	FOnSequenceStepChanged OnSequenceStepChanged;

private:
	friend class UTransitionSequencePlayer;
	friend class FOpenLevelTransitionLatentAction;
	friend class UTransitionBlueprintLibrary;

	/** Stops and releases the current audio component. */
	void StopAndClearAudio();

	/** Plays the preset's one-shot transition sound, if it has one. */
	void PlayTransitionSound(UTransitionPreset* Preset);

	/**
	 * Takes an effect of EffectClass from the pool, or creates one.
	 * Returns null (with an error) if the object does not implement ITransitionEffect.
	 */
	TScriptInterface<ITransitionEffect> AcquireEffect(UClass* EffectClass);

	/**
	 * Prepares Effect for the transition that StartTransition has just set up: initializes it with
	 * the preset, applies invert and parameter overrides, and shows the start progress (full
	 * coverage for Reverse).
	 */
	void SetupEffect(const TScriptInterface<ITransitionEffect>& Effect, UWorld* World, UTransitionPreset* Preset, bool bInvert, const FTransitionParameters& Params);

	/** Returns true while the game is paused and the current preset has bTickWhenPaused off. CurrentPreset must be set. */
	bool IsFrozenByPause() const;

	/** Limits a hitch-sized delta time, so that a level load or a stall does not skip the transition. */
	float LimitDeltaTime(float DeltaTime) const;

	/** Maps raw progress through the current preset's easing. CurrentPreset must be set. */
	float EaseProgress(float RawProgress) const;

	/** Cleans up Effect and returns it to the object pool. */
	void ReleaseEffect(const TScriptInterface<ITransitionEffect>& Effect);

	/**
	 * Plays the Quick Fade nodes' black fade: DA_FadeToBlack's effect class and material with
	 * default preset settings and the given duration.
	 */
	void PlayQuickFade(float Duration, ETransitionMode Mode);

	/**
	 * Body of StartTransition, also used by the sequence player for each entry. With
	 * bIsSequenceStep, the effect of the previous entry is replaced without exposing the scene.
	 */
	void BeginTransition(UTransitionPreset* Preset, ETransitionMode Mode, float PlaySpeed, bool bInvert, bool bHoldAtMax, FTransitionParameters OverrideParams, bool bIsSequenceStep);

	/** Body of StopTransition, without stopping a running sequence. */
	void EndTransition();

	/** Marks the current transition as completed, broadcasts OnTransitionCompleted, and ends it or hands over to the running sequence. */
	void CompleteTransition();

	/**
	 * Ends a transition that has just completed. If it finished with the screen covered,
	 * the effect is kept on screen (see bIsCoveringScreen); otherwise it is stopped.
	 */
	void FinishCompletedTransition();

	/** Returns true if the current transition ends with the screen covered (Forward without Invert, or Reverse with Invert). */
	bool EndsCoveringScreen() const;

	/** Releases what lives in a world that is torn down (level travel): a kept covering effect, and the volume of a playing PostProcess effect. */
	void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	/** Cleans up the current effect and returns it to the object pool. */
	void CleanupAndPoolCurrentEffect();

	/**
	 * Blocks movement and look input of the first local player for a preset with bAutoBlockInput,
	 * and hides the player's HUD. The pawn stays visible. No-op if input is already blocked.
	 */
	void BlockInput();

	/** Takes back exactly what BlockInput has done. No-op if input is not blocked. */
	void UnblockInput();

	/**
	 * Applies the input block to the current player controller and HUD, and again after a possession, which resets it.
	 * @param bAfterPossess	True when called from the controller's event for a new pawn.
	 */
	void UpdateInputBlock(bool bAfterPossess = false);

	/** Internal helper to return an effect to the pool with size checks. */
	void ReturnEffectToPool(UObject* EffectObj);

	/** Pool of available transition effects. */
	UPROPERTY(Transient)
	TMap<UClass*, FTransitionEffectPool> EffectPool;

	/** The current transition preset. */
	UPROPERTY(Transient)
	TObjectPtr<UTransitionPreset> CurrentPreset;

	/** The current active effect instance. */
	UPROPERTY(Transient)
	TScriptInterface<ITransitionEffect> CurrentEffect;

	/** The current active audio component. */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> CurrentAudioComponent;

	/** Current transition mode. */
	ETransitionMode CurrentMode = ETransitionMode::Forward;

	/** Current normalized progress of the transition (0.0 to 1.0). */
	float CurrentProgress = 0.0f;

	/** Whether a transition is currently active. */
	bool bIsTransitionActive = false;

	/** Whether to automatically stop the transition when reverse completes. */
	bool bAutoStopOnReverseComplete = false;

	/** Whether the completion event has been triggered for the current transition. */
	bool bHasCompleted = false;

	/** Whether the current transition's mask is inverted. */
	bool bIsInverted = false;

	/** Whether the transition should hold when it reaches max progress (1.0). */
	bool bShouldHoldAtMax = false;

	/** Whether the transition is currently holding at max progress. */
	bool bIsHolding = false;

	/**
	 * Whether a completed transition's effect is being kept on screen at full coverage.
	 * The transition no longer ticks, but the effect, preset, input blocking and sound stay
	 * in place until the next StartTransition, ReverseTransition / InvertTransition,
	 * StopTransition / ForceClear, or level travel.
	 */
	bool bIsCoveringScreen = false;

	/**
	 * Changes whenever a transition starts, is inverted or ends. Tick compares it around its
	 * broadcasts to notice that a handler has replaced or stopped the transition being ticked.
	 */
	uint32 TransitionSerial = 0;

	/** GFrameCounter when playback last started, reversed or was inverted (see LimitDeltaTime). */
	uint64 PlaybackStartFrame = 0;

	/** Current playback speed multiplier. */
	float CurrentPlaySpeed = 1.0f;

	/** Registered progress threshold values (0.0 to 1.0). */
	TArray<float> ProgressThresholds;

	/** Tracks whether each threshold has already been fired for the current transition. */
	TArray<bool> ThresholdFired;

	/** The eased progress from the previous tick, used for threshold crossing detection. */
	float PreviousEasedProgress = 0.0f;

	/** True from BlockInput to UnblockInput, also while there is no player controller to block. */
	bool bIsInputBlocked = false;

	/**
	 * True while InputBlockedController's counter for ignored move input includes the input block.
	 * False once the game has given control back early.
	 */
	bool bHasBlockedMoveInput = false;

	/** The same for look input. */
	bool bHasBlockedLookInput = false;

	/** True if InputBlockedController has unpossessed its pawn and not reported a new one since. */
	bool bHasUnpossessed = false;

	/** Whether InputBlockedController was in cinematic mode when UpdateInputBlock last ran. */
	bool bWasInCinematicMode = false;

	/** True if InputBlockedHUD was visible before the input block has hidden it. */
	bool bHasHiddenHUD = false;

	/** The controller whose input is blocked. Invalid while input is not blocked. */
	TWeakObjectPtr<APlayerController> InputBlockedController;

	/** The pawn InputBlockedController had when its input was last blocked (see UpdateInputBlock). */
	TWeakObjectPtr<APawn> InputBlockedPawn;

	/** The same for its AcknowledgedPawn, which only network clients change on its own. */
	TWeakObjectPtr<APawn> InputBlockedAcknowledgedPawn;

	/** The HUD the input block has dealt with. */
	TWeakObjectPtr<AHUD> InputBlockedHUD;

	/** Cached default fade preset to avoid runtime loading. */
	UPROPERTY(Transient)
	TObjectPtr<UTransitionPreset> DefaultFadePreset;

	/**
	 * Transient preset reused by every Quick Fade call (created on first use), so Quick Fade does
	 * not allocate a preset per call. Only its DefaultDuration changes between calls.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UTransitionPreset> QuickFadePreset;

	// Level Transition State

	/** Whether to automatically play a reverse transition when a new level finishes loading. */
	bool bAutoReverseOnLevelLoad = false;

	/** The level of the level transition in progress, until the travel has begun or the transition is cancelled. */
	FName PendingLevelName;

	/** The duration to use for the pending level transition. */
	float PendingDuration = 1.0f;

	/** The preset to use for the pending level transition. */
	UPROPERTY()
	TObjectPtr<UTransitionPreset> PendingPreset;

	/**
	 * Whether the fade-out of a level transition has started and has not completed yet.
	 * Stopping, replacing or force-clearing it cancels the level transition (see
	 * CancelPendingLevelTransition).
	 */
	bool bIsLevelFadeOutPending = false;

	/**
	 * Whether PendingLevelName is to be opened by the next frame's Tick. StopTransition and
	 * StartTransition do not cancel it. ForceClear and another level transition do, and it is
	 * dropped in favor of another travel (see OpenQueuedLevel and OnWorldCleanup).
	 */
	bool bIsLevelOpenQueued = false;

	/** GFrameCounter when bIsLevelOpenQueued was set (see OpenQueuedLevel). */
	uint64 LevelOpenQueuedFrame = 0;

	/** IsTravelRequested when bIsLevelOpenQueued was set (see OpenQueuedLevel). */
	bool bWasTravelRequestedBeforeQueue = false;

	/** Has LevelName opened by the next frame's Tick. */
	void QueueLevelOpen(FName LevelName);

	/** Returns true if the engine is already on its way to another level. */
	bool IsTravelRequested() const;

	/** Opens the queued level once the frame it was queued in is over. */
	void OpenQueuedLevel();

	/**
	 * Drops the pending level transition: its level is not opened, and no auto-reverse fade-in
	 * plays on the next level load (this includes one prepared with PrepareAutoReverseTransition).
	 */
	void CancelPendingLevelTransition();

	/** Callback fired after a new level is loaded. Triggers the auto-reverse fade-in if configured. */
	void OnPostLoadMapWithWorld(UWorld* LoadedWorld);

	// --- Sequence State ---

	/**
	 * Lazily created playback engine for transition sequences. Owns all sequence
	 * state (current sequence, step index, loop iteration, delay) and drives
	 * BeginTransition per entry. This subsystem remains the Blueprint-facing API,
	 * ticks the player and tells it when an entry's transition has completed.
	 */
	UPROPERTY(Transient)
	TObjectPtr<UTransitionSequencePlayer> SequencePlayer;
};
