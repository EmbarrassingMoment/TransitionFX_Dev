// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#include "TransitionManagerSubsystem.h"
#include "TransitionFXConfig.h"
#include "TransitionFXEasing.h"
#include "TransitionFXSettings.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/StreamableManager.h"
#include "TransitionPreset.h"
#include "TransitionSequence.h"
#include "TransitionSequencePlayer.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "Curves/CurveFloat.h"
#include "HAL/IConsoleManager.h"
#include "PostProcessTransitionEffect.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TransitionFX.h"

namespace
{
	/** Force-clears the subsystem of World's game instance, or of every game instance if World has none (e.g. the editor world). */
	void ForceClearFromConsole(UWorld* World)
	{
		TArray<const UGameInstance*> GameInstances;
		if (World && World->GetGameInstance())
		{
			GameInstances.Add(World->GetGameInstance());
		}
		else if (GEngine)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				GameInstances.Add(Context.OwningGameInstance);
			}
		}

		for (const UGameInstance* GameInstance : GameInstances)
		{
			if (UTransitionManagerSubsystem* Manager = UGameInstance::GetSubsystem<UTransitionManagerSubsystem>(GameInstance))
			{
				Manager->ForceClear();
			}
		}
	}

	// Registered once for the process: PIE with several players has one subsystem per player.
	FAutoConsoleCommandWithWorld ForceClearCommand(
		TEXT("TransitionFX.ForceClear"),
		TEXT("Forcefully clears any active transition and resets input."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ForceClearFromConsole));

	/** What the two ignore-input counters of a controller hold. */
	struct FInputLocks
	{
		int32 Move = 0;
		int32 Look = 0;
	};

	/**
	 * Sets both counters to zero and returns what they held. Calls AController's versions, which work
	 * on the plain counters, in case a game class overrides them.
	 */
	FInputLocks TakeInputLocks(APlayerController& PC)
	{
		FInputLocks Locks;
		for (; PC.AController::IsMoveInputIgnored(); ++Locks.Move)
		{
			PC.AController::SetIgnoreMoveInput(false);
		}
		for (; PC.AController::IsLookInputIgnored(); ++Locks.Look)
		{
			PC.AController::SetIgnoreLookInput(false);
		}
		return Locks;
	}

	/** Raises both counters by Locks. */
	void AddInputLocks(APlayerController& PC, const FInputLocks& Locks)
	{
		for (int32 i = 0; i < Locks.Move; ++i)
		{
			PC.AController::SetIgnoreMoveInput(true);
		}
		for (int32 i = 0; i < Locks.Look; ++i)
		{
			PC.AController::SetIgnoreLookInput(true);
		}
	}

	/**
	 * Returns true if a possession has taken the input block out of a counter that now holds NumLocks.
	 * If in doubt it returns false: a lock of the game may then end with the transition, while counting
	 * the block twice would leave input blocked for good.
	 */
	bool HasPossessionResetBlock(int32 NumLocks, bool bIsResettable, bool bWasInCinematicMode, bool bIsInCinematicMode)
	{
		if (NumLocks == 0)
		{
			return true;
		}
		if (bIsResettable)
		{
			// The locks are the game's, set after the reset. But if a cinematic was playing, it may have
			// prevented the reset and ended since.
			return !bWasInCinematicMode;
		}
		// Either the reset did not happen, or a cinematic has started since. Its own lock is then the only one.
		return bIsInCinematicMode && NumLocks == 1;
	}
}

/** Preloads default assets and binds the level travel delegates. */
void UTransitionManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Preload default assets to avoid hitching during gameplay
	GetDefaultFadePreset();

	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UTransitionManagerSubsystem::OnPostLoadMapWithWorld);
	FWorldDelegates::OnWorldCleanup.AddUObject(this, &UTransitionManagerSubsystem::OnWorldCleanup);
}

/** Lazily loads and caches the default Fade to Black preset from the configured asset path. */
UTransitionPreset* UTransitionManagerSubsystem::GetDefaultFadePreset()
{
	if (!DefaultFadePreset)
	{
		DefaultFadePreset = LoadObject<UTransitionPreset>(nullptr, TransitionFXConfig::DefaultFadePresetPath);
	}
	return DefaultFadePreset;
}

/**
 * Plays a black fade with DA_FadeToBlack's effect class and material and default preset settings,
 * through one transient preset that is reused across calls.
 */
void UTransitionManagerSubsystem::PlayQuickFade(float Duration, ETransitionMode Mode)
{
	if (!QuickFadePreset)
	{
		QuickFadePreset = NewObject<UTransitionPreset>(this);
	}

	// Resolve the effect and material until a material is found (a missing material is looked up
	// again on the next call).
	if (!QuickFadePreset->TransitionMaterial)
	{
		if (UTransitionPreset* FadeData = GetDefaultFadePreset())
		{
			QuickFadePreset->EffectClass = FadeData->EffectClass;
			QuickFadePreset->TransitionMaterial = FadeData->TransitionMaterial;
		}
		else
		{
			// Fallback to manual setup if DataAsset is missing
			QuickFadePreset->EffectClass = UPostProcessTransitionEffect::StaticClass();
			QuickFadePreset->TransitionMaterial = LoadObject<UMaterialInterface>(nullptr, TransitionFXConfig::FallbackFadeMaterialPath);

			if (!QuickFadePreset->TransitionMaterial)
			{
				UE_LOG(LogTransitionFX, Warning, TEXT("QuickFade: Could not find DA_FadeToBlack or M_Transition_Fade. Transition may not be visible."));
			}
		}
	}

	// Writing the duration into the shared preset is safe: CurrentPreset points at it only while a
	// Quick Fade plays (or covers the screen), and the StartTransition below replaces that transition.
	QuickFadePreset->DefaultDuration = Duration;

	FTransitionParameters Params;
	Params.VectorParams.Add(TransitionFXConfig::ColorParamName, FLinearColor::Black);

	StartTransition(QuickFadePreset, Mode, 1.0f, false, false, Params);
}

/** Removes delegates, and empties the effect pool. */
void UTransitionManagerSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	FWorldDelegates::OnWorldCleanup.RemoveAll(this);

	// Clean up any active transition or sequence before releasing the pool
	ForceClear();

	EffectPool.Empty();

	Super::Deinitialize();
}

/**
 * Advances the active transition's progress based on delta time, applies easing,
 * and handles completion, hold, and reverse logic.
 */
void UTransitionManagerSubsystem::Tick(float DeltaTime)
{
	UpdateInputBlock();
	OpenQueuedLevel();

	if (!bIsTransitionActive || !CurrentPreset || IsFrozenByPause())
	{
		return;
	}

	// Between two entries of a sequence: wait, then start the next entry.
	if (IsSequencePlaying())
	{
		SequencePlayer->Tick(LimitDeltaTime(DeltaTime));

		// The next entry has replaced the transition, the sequence has finished, or a handler of
		// either has stopped it.
		if (!bIsTransitionActive || !CurrentPreset)
		{
			return;
		}
	}

	// Only now, because the player may just have started an entry: a hitch before its first frame
	// must not advance it.
	DeltaTime = LimitDeltaTime(DeltaTime);

	float Duration = CurrentPreset->DefaultDuration;
	float BaseDelta = (Duration > 0.0f) ? (DeltaTime / Duration) : 1.0f;
	float DeltaProgress = BaseDelta * CurrentPlaySpeed;

	if (CurrentMode == ETransitionMode::Reverse)
	{
		CurrentProgress -= DeltaProgress;
	}
	else
	{
		CurrentProgress += DeltaProgress;
	}

	CurrentProgress = FMath::Clamp(CurrentProgress, 0.0f, 1.0f);
	float RawProgress = CurrentProgress;

	float EasedProgress = EaseProgress(RawProgress);

	if (CurrentEffect)
	{
		CurrentEffect->UpdateProgress(EasedProgress);
	}

	// The handlers of the broadcasts below may start, invert or stop a transition. The values above
	// then belong to a transition that is over, so this tick ends (see TransitionSerial).
	const uint32 Serial = TransitionSerial;

	OnTransitionProgressChanged.Broadcast(EasedProgress);
	if (TransitionSerial != Serial)
	{
		return;
	}

	// Check Progress Thresholds
	for (int32 i = 0; i < ProgressThresholds.Num(); ++i)
	{
		if (!ThresholdFired[i])
		{
			const float T = ProgressThresholds[i];
			const bool bCrossedForward = PreviousEasedProgress < T && EasedProgress >= T;
			const bool bCrossedReverse = PreviousEasedProgress > T && EasedProgress <= T;
			if (bCrossedForward || bCrossedReverse)
			{
				ThresholdFired[i] = true;
				OnProgressThresholdReached.Broadcast(T);
				if (TransitionSerial != Serial)
				{
					return;
				}
			}
		}
	}
	PreviousEasedProgress = EasedProgress;

	// Check Completion
	if (CurrentMode == ETransitionMode::Reverse)
	{
		if (RawProgress > 0.0f)
		{
			return;
		}
	}
	else
	{
		if (RawProgress < 1.0f)
		{
			return;
		}

		if (bIsHolding)
		{
			CurrentProgress = 1.0f;
			return;
		}

		if (bShouldHoldAtMax && !bHasCompleted)
		{
			bIsHolding = true;
			OnTransitionHoldStarted.Broadcast();
			return;
		}
	}

	if (!bHasCompleted)
	{
		CompleteTransition();
	}
}

/** Broadcasts OnTransitionCompleted, then ends the transition or lets the running sequence go on. */
void UTransitionManagerSubsystem::CompleteTransition()
{
	bHasCompleted = true;

	// From here on, stopping or replacing the transition no longer cancels the level transition.
	if (bIsLevelFadeOutPending)
	{
		QueueLevelOpen(PendingLevelName);
	}

	const uint32 Serial = TransitionSerial;
	OnTransitionCompleted.Broadcast();

	// A completion handler may already have started, inverted or stopped a transition (the serial
	// has changed) or reversed this one (it is no longer completed). Then there is nothing to finish.
	if (TransitionSerial != Serial || !bHasCompleted)
	{
		return;
	}

	if (IsSequencePlaying())
	{
		// Keep the effect on screen: the next entry replaces it in one step, so that no frame
		// between two entries shows the background. FinishSequence finishes the last entry.
		SequencePlayer->OnStepCompleted();
	}
	else if (CurrentMode == ETransitionMode::Forward || bAutoStopOnReverseComplete)
	{
		// A transition that ends revealed is stopped, one that ends covering the screen (a
		// fade-out) keeps its effect on screen without ticking.
		FinishCompletedTransition();
	}
}

/**
 * Keeps a hitch from skipping the transition. The delta time is unclamped wall-clock time, so the
 * time a level took to load would otherwise count as time the fade-in has already played.
 */
float UTransitionManagerSubsystem::LimitDeltaTime(float DeltaTime) const
{
	if (DeltaTime <= TransitionFXConfig::MaxTickDeltaTime)
	{
		return DeltaTime;
	}

	// In the frame playback started in, and in the one after it, the long time passed before the
	// first frame of the transition was shown. (When playback starts while a level loads, the load
	// time arrives in the second of these ticks.)
	return (GFrameCounter <= PlaybackStartFrame + 1) ? 0.0f : TransitionFXConfig::MaxTickDeltaTime;
}

/**
 * Ticks while a transition is playing, while input is blocked (which lasts as long as a covering
 * effect stays on screen), and while a level is about to be opened.
 */
bool UTransitionManagerSubsystem::IsTickable() const
{
	return bIsTransitionActive || bIsInputBlocked || bIsLevelOpenQueued;
}

/**
 * Asynchronously streams in soft-referenced presets, then performs synchronous shader warmup.
 * Fires the OnComplete delegate when all presets are loaded and warmed up.
 */
void UTransitionManagerSubsystem::AsyncLoadTransitionPresets(const TArray<TSoftObjectPtr<UTransitionPreset>>& SoftPresets, FTransitionPreloadCompleteDelegate OnComplete)
{
	// Create Path List
	TArray<FSoftObjectPath> ItemsToStream;
	for (const auto& Ref : SoftPresets)
	{
		if (!Ref.IsNull())
		{
			ItemsToStream.Add(Ref.ToSoftObjectPath());
		}
	}

	if (ItemsToStream.IsEmpty())
	{
		OnComplete.ExecuteIfBound();
		return;
	}

	// Get StreamableManager (from AssetManager)
	FStreamableManager& Streamable = UAssetManager::GetStreamableManager();

	// Kick Async Load
	const TSharedPtr<FStreamableHandle> Handle = Streamable.RequestAsyncLoad(ItemsToStream, FStreamableDelegate::CreateWeakLambda(this, [this, SoftPresets, OnComplete]()
	{
		// Post-Load Processing
		TArray<UTransitionPreset*> LoadedPresets;
		for (const auto& Ref : SoftPresets)
		{
			if (UTransitionPreset* Preset = Ref.Get())
			{
				LoadedPresets.Add(Preset);
			}
		}

		// Execute Shader Warmup (Synchronous Preload)
		PreloadTransitionPresets(LoadedPresets);

		// Notify Completion
		OnComplete.ExecuteIfBound();
	}));

	// Without a handle the request was rejected (a malformed path), and the callback never runs.
	if (!Handle)
	{
		OnComplete.ExecuteIfBound();
	}
}

/**
 * Orchestrates a "Fade Out -> Open Level -> Fade In" sequence: starts the fade-out and prepares the
 * fade-in. CompleteTransition queues the level once the fade-out has completed.
 */
void UTransitionManagerSubsystem::OpenLevelWithTransition(const UObject* WorldContextObject, FName LevelName, UTransitionPreset* Preset, float Duration)
{
	// A repeated request (e.g. a double click on a button that the fade-out does not cover) must
	// not start the fade-out again, also while the engine is still on its way to the level.
	if (PendingLevelName == LevelName && (bIsLevelFadeOutPending || bIsLevelOpenQueued || IsTravelRequested()))
	{
		UE_LOG(LogTransitionFX, Log, TEXT("OpenLevelWithTransition: The level transition to '%s' is already in progress. Ignoring the repeated request."), *LevelName.ToString());
		return;
	}

	if (!Preset)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("OpenLevelWithTransition: Null Preset provided. Falling back to default fade."));
		Preset = GetDefaultFadePreset();
	}

	if (IsSequencePlaying())
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("OpenLevelWithTransition called while a sequence is playing. Cancelling sequence."));
	}

	// Replace the current transition, sequence or level transition before recording the new one.
	// The new effect is created in this same frame, so no frame exposes the scene.
	if (bIsLevelFadeOutPending || bIsLevelOpenQueued)
	{
		CancelPendingLevelTransition();
	}
	StopTransition();

	// Without a playable preset the fade-out could never start (or complete), so the level
	// would never open. Open it without a transition instead of failing the level change.
	if (!Preset || !Preset->IsPlayable())
	{
		UE_LOG(LogTransitionFX, Error, TEXT("OpenLevelWithTransition: No playable preset (the default fade preset could not be loaded, or the preset has no TransitionMaterial or EffectClass). Opening '%s' without a transition."), *LevelName.ToString());
		QueueLevelOpen(LevelName);
		return;
	}

	PendingLevelName = LevelName;
	bIsLevelFadeOutPending = true;
	PrepareAutoReverseTransition(Preset, Duration);

	// Start Fade Out (Forward, Invert=False)
	StartTransition(Preset, ETransitionMode::Forward, TransitionFXConfig::CalculatePlaySpeed(Preset->DefaultDuration, Duration), false);
}

/** Has the level opened by the Tick of the next frame. */
void UTransitionManagerSubsystem::QueueLevelOpen(FName LevelName)
{
	PendingLevelName = LevelName;
	bIsLevelFadeOutPending = false;
	bIsLevelOpenQueued = true;
	LevelOpenQueuedFrame = GFrameCounter;
	bWasTravelRequestedBeforeQueue = IsTravelRequested();
}

/** Returns true if the engine is about to open a level, is connecting to a server, or is in a seamless travel. */
bool UTransitionManagerSubsystem::IsTravelRequested() const
{
	const FWorldContext* WorldContext = GetGameInstance()->GetWorldContext();
	if (WorldContext && (!WorldContext->TravelURL.IsEmpty() || WorldContext->PendingNetGame))
	{
		return true;
	}

	const UWorld* World = GetWorld();
	return World && (!World->NextURL.IsEmpty() || World->IsInSeamlessTravel());
}

/**
 * Opens the queued level, one frame after it was queued. Travel destroys this world at the start of
 * the frame after OpenLevel, so OpenLevelWithTransitionAndWait needs that frame to fire Completed.
 */
void UTransitionManagerSubsystem::OpenQueuedLevel()
{
	if (!bIsLevelOpenQueued || GFrameCounter <= LevelOpenQueuedFrame)
	{
		return;
	}

	// The auto-reverse fade-in stays prepared for the next level load.
	bIsLevelOpenQueued = false;

	// The game may have asked for a level itself since the fade-out completed, e.g. from the Completed
	// pin of OpenLevelWithTransitionAndWait to add options. OpenLevel would replace that request. An
	// older one (a server waits a few seconds before it travels) is replaced, as OpenLevel does.
	if (!bWasTravelRequestedBeforeQueue && IsTravelRequested())
	{
		UE_LOG(LogTransitionFX, Log, TEXT("OpenLevelWithTransition: '%s' is not opened, because another level has been requested after the fade-out."), *PendingLevelName.ToString());
		return;
	}

	UGameplayStatics::OpenLevel(this, PendingLevelName);
}

/** Clears the pending level transition state. */
void UTransitionManagerSubsystem::CancelPendingLevelTransition()
{
	if (bIsLevelFadeOutPending || bIsLevelOpenQueued)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("TransitionFX: Level transition to '%s' cancelled because it was stopped or replaced before the level was opened."), *PendingLevelName.ToString());
	}

	bIsLevelFadeOutPending = false;
	bIsLevelOpenQueued = false;
	bAutoReverseOnLevelLoad = false;
	PendingLevelName = NAME_None;
	PendingPreset = nullptr;
	PendingDuration = 1.0f;
}

/** Stores preset and duration for an auto-reverse transition on the next level load without starting playback. */
void UTransitionManagerSubsystem::PrepareAutoReverseTransition(UTransitionPreset* Preset, float Duration)
{
	PendingPreset = Preset;
	PendingDuration = Duration;
	bAutoReverseOnLevelLoad = true;
}

/** Called after a new level is loaded. Triggers the auto-reverse fade-in if one was prepared. */
void UTransitionManagerSubsystem::OnPostLoadMapWithWorld(UWorld* LoadedWorld)
{
	// The delegate is shared by all game instances of the process (PIE with several players), and it
	// reports a failed load with a null world. A prepared fade-in waits for our own next level.
	if (!LoadedWorld || LoadedWorld != GetWorld())
	{
		return;
	}

	// The engine calls BeginPlay before this delegate. A level transition that is in progress now was
	// started there (OnWorldCleanup has reset the flags of an earlier one), so the prepared fade-in
	// belongs to the level it is going to open. Starting it here would cancel the level transition.
	if (bIsLevelFadeOutPending || bIsLevelOpenQueued)
	{
		return;
	}

	if (bAutoReverseOnLevelLoad)
	{
		bAutoReverseOnLevelLoad = false;

		if (PendingPreset)
		{
			float PlaySpeed = TransitionFXConfig::CalculatePlaySpeed(PendingPreset->DefaultDuration, PendingDuration);

			// Start Fade In (Forward, Invert=True to go from Black to Clear if using standard mask behavior)
			StartTransition(PendingPreset, ETransitionMode::Forward, PlaySpeed, true);
		}
	}
	else if (bIsHolding && Cast<UPostProcessTransitionEffect>(CurrentEffect.GetObject()))
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("TransitionFX: The level changed while '%s' was holding. Its post-process effect was removed with the old level, so the new level is not covered. To cover a level change, use OpenLevelWithTransition, or call PrepareAutoReverseTransition before opening the level."), *GetNameSafe(CurrentPreset));
	}
}

/**
 * Synchronously creates temporary dynamic material instances for each unique material
 * to force PSO (Pipeline State Object) compilation and shader cache warmup.
 */
void UTransitionManagerSubsystem::PreloadTransitionPresets(const TArray<UTransitionPreset*>& Presets)
{
	if (Presets.IsEmpty())
	{
		return;
	}

	UE_LOG(LogTransitionFX, Log, TEXT("Preloading %d Transition Presets..."), Presets.Num());

	TSet<UMaterialInterface*> ProcessedMaterials;

	for (UTransitionPreset* Preset : Presets)
	{
		if (Preset && Preset->TransitionMaterial)
		{
			bool bIsAlreadyInSet = false;
			ProcessedMaterials.Add(Preset->TransitionMaterial, &bIsAlreadyInSet);

			if (bIsAlreadyInSet)
			{
				continue;
			}

			// Create a temporary Dynamic Material Instance (MID)
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Preset->TransitionMaterial, this);

			if (MID)
			{
				// Set a scalar parameter to ensure the uniform buffer is initialized
				MID->SetScalarParameterValue(TransitionFXConfig::ProgressParamName, 0.0f);

				// Do not store this MID. We want it to be garbage collected immediately.
				// The sole purpose is to force the engine to compile/cache the PSOs (Pipeline State Objects) for this material.
			}
		}
	}
}

/** Returns a used effect object to the pool, capping at the configured max pool size to prevent memory bloat. */
void UTransitionManagerSubsystem::ReturnEffectToPool(UObject* EffectObj)
{
	if (!EffectObj)
	{
		return;
	}

	FTransitionEffectPool& Pool = EffectPool.FindOrAdd(EffectObj->GetClass());

	// Cap the pool size to prevent memory bloat (configurable in Project Settings > Plugins > TransitionFX)
	const int32 MaxPoolSize = GetDefault<UTransitionFXSettings>()->MaxPoolSizePerEffectClass;
	if (Pool.Effects.Num() < MaxPoolSize)
	{
		Pool.Effects.Add(EffectObj);
	}
	else
	{
		// Do nothing. Let the Garbage Collector handle the unreferenced object.
		UE_LOG(LogTransitionFX, Verbose, TEXT("Pool for %s is full. Discarding effect instance for GC."), *EffectObj->GetClass()->GetName());
	}
}

/** Stops the current audio component and releases the reference. */
void UTransitionManagerSubsystem::StopAndClearAudio()
{
	if (CurrentAudioComponent)
	{
		if (CurrentAudioComponent->IsPlaying())
		{
			CurrentAudioComponent->Stop();
		}
		CurrentAudioComponent = nullptr;
	}
}

/** Plays the preset's one-shot transition sound, if it has one. */
void UTransitionManagerSubsystem::PlayTransitionSound(UTransitionPreset* Preset)
{
	if (!Preset->TransitionSound)
	{
		return;
	}

	CurrentAudioComponent = UGameplayStatics::SpawnSound2D(
		this,
		Preset->TransitionSound,
		Preset->SoundVolume,
		Preset->SoundPitch
	);

	if (!CurrentAudioComponent)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("TransitionFX: Failed to spawn transition sound for Preset '%s'."), *Preset->GetName());
	}
}

/** Takes an effect from the pool (reusing an instance avoids allocation and GC pressure), or creates one. */
TScriptInterface<ITransitionEffect> UTransitionManagerSubsystem::AcquireEffect(UClass* EffectClass)
{
	UObject* EffectObj = nullptr;

	FTransitionEffectPool& Pool = EffectPool.FindOrAdd(EffectClass);
	if (Pool.Effects.Num() > 0)
	{
		EffectObj = Pool.Effects.Pop();
	}

	if (!EffectObj)
	{
		EffectObj = NewObject<UObject>(this, EffectClass);
	}

	if (!EffectObj || !EffectObj->Implements<UTransitionEffect>())
	{
		UE_LOG(LogTransitionFX, Error, TEXT("Failed to create or retrieve transition effect instance."));
		return TScriptInterface<ITransitionEffect>();
	}

	return TScriptInterface<ITransitionEffect>(EffectObj);
}

/** Initializes the effect for the current transition and shows its start value. */
void UTransitionManagerSubsystem::SetupEffect(const TScriptInterface<ITransitionEffect>& Effect, UWorld* World, UTransitionPreset* Preset, bool bInvert, const FTransitionParameters& Params)
{
	Effect->Initialize(World, Preset);
	Effect->SetInvert(bInvert);
	Effect->SetParameters(Params);

	// Apply the start progress right away. Otherwise, when the transition is started after this
	// frame's Tick (e.g. from an OnTransitionCompleted handler), one frame would render at the
	// material's default Progress, which is halfway for many materials. Reverse starts at full
	// coverage, whatever the easing curve returns for 1.0.
	Effect->UpdateProgress(CurrentMode == ETransitionMode::Reverse ? 1.0f : EaseProgress(0.0f));
}

/** Maps raw progress through the current preset's easing. */
float UTransitionManagerSubsystem::EaseProgress(float RawProgress) const
{
	return TransitionFXEasing::Apply(RawProgress, CurrentPreset->EasingType, CurrentPreset->ProgressCurve);
}

/** Cleans up the effect and returns it to the pool. */
void UTransitionManagerSubsystem::ReleaseEffect(const TScriptInterface<ITransitionEffect>& Effect)
{
	if (!Effect)
	{
		return;
	}

	Effect->Cleanup();

	if (UObject* EffectObj = Effect.GetObject())
	{
		ReturnEffectToPool(EffectObj);
	}
}

/** Cleans up the current effect, returns it to the pool, and clears the reference. */
void UTransitionManagerSubsystem::CleanupAndPoolCurrentEffect()
{
	ReleaseEffect(CurrentEffect);
	CurrentEffect = nullptr;
}

/**
 * Blocks movement and look input of the first local player, and hides the player's HUD: a HUD
 * drawn on the canvas would show on top of a post-process effect. Does nothing if input is already
 * blocked, so the steps of a sequence can call it again.
 *
 * Uses the controller's ignore-input counters rather than SetCinematicMode: cinematic mode is one
 * switch shared with Level Sequences, so ending it here would also end the input block of a
 * cinematic that is playing.
 */
void UTransitionManagerSubsystem::BlockInput()
{
	bIsInputBlocked = true;
	UpdateInputBlock();
}

/** Takes back what BlockInput has done. Does nothing if input is not blocked. */
void UTransitionManagerSubsystem::UnblockInput()
{
	if (APlayerController* PC = InputBlockedController.Get())
	{
		PC->GetOnNewPawnNotifier().RemoveAll(this);
		if (bHasBlockedMoveInput)
		{
			PC->SetIgnoreMoveInput(false);
		}
		if (bHasBlockedLookInput)
		{
			PC->SetIgnoreLookInput(false);
		}

		if (AHUD* HUD = bHasHiddenHUD ? InputBlockedHUD.Get() : nullptr)
		{
			HUD->bShowHUD = true;
			PC->SetVirtualJoystickVisibility(true);
		}
	}

	bIsInputBlocked = false;
	bHasBlockedMoveInput = false;
	bHasBlockedLookInput = false;
	bHasUnpossessed = false;
	bHasHiddenHUD = false;
	InputBlockedController.Reset();
	InputBlockedPawn.Reset();
	InputBlockedAcknowledgedPawn.Reset();
	InputBlockedHUD.Reset();
}

/**
 * Applies the input block to the player controller, and again whenever the engine has undone it: a
 * new controller or HUD after travel, or a possession, which resets the ignore-input counters.
 * Called every tick, but leaves the counters alone otherwise, so the game can give the player
 * control back early. bAfterPossess is true when the controller has just reported a possession.
 */
void UTransitionManagerSubsystem::UpdateInputBlock(bool bAfterPossess)
{
	if (!bIsInputBlocked)
	{
		return;
	}

	const UGameInstance* GameInstance = GetGameInstance();
	APlayerController* PC = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}

	if (PC != InputBlockedController.Get())
	{
		// The first controller, or one that has replaced the blocked one. That one may still exist.
		UnblockInput();
		bIsInputBlocked = true;

		InputBlockedController = PC;
		InputBlockedPawn = PC->GetPawn();
		InputBlockedAcknowledgedPawn = PC->AcknowledgedPawn.Get();
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		bHasBlockedMoveInput = true;
		bHasBlockedLookInput = true;

		// Do not wait for the next tick after a respawn. If the game set an input lock of its own
		// before that, it would be taken for this one, and released at the end of the transition.
		// (The engine has no such event on a network client.)
		PC->GetOnNewPawnNotifier().AddWeakLambda(this, [this](APawn* NewPawn)
		{
			bHasUnpossessed = NewPawn == nullptr;
			UpdateInputBlock(/*bAfterPossess=*/NewPawn != nullptr);
		});
	}
	else
	{
		// Losing the pawn does not reset the counters. On a network client the server confirms a
		// possession some time after the pawn has changed, and that resets them once more:
		// AcknowledgedPawn changes with it.
		const TWeakObjectPtr<APawn> Pawn = PC->GetPawn();
		const TWeakObjectPtr<APawn> AcknowledgedPawn = PC->AcknowledgedPawn.Get();
		const bool bHasNewPawn = Pawn.IsValid() && Pawn != InputBlockedPawn;
		const bool bHasPossessed = bAfterPossess || bHasNewPawn || AcknowledgedPawn != InputBlockedAcknowledgedPawn;

		// Possessing the same pawn again only reports that it was unpossessed, so the possession is first
		// seen here. A pawn assigned with SetPawn is not one: that does not reset the counters.
		if (bHasNewPawn && bHasUnpossessed)
		{
			bHasUnpossessed = false;
			bAfterPossess |= PC->HasAuthority() && Pawn->GetController() == PC;
		}
		InputBlockedPawn = Pawn;
		InputBlockedAcknowledgedPawn = AcknowledgedPawn;

		// Call AController's version, which reads the plain counter, in case a game class overrides
		// it. Counting twice would leave input blocked for good.
		bool bBlockMove = bHasPossessed && !PC->AController::IsMoveInputIgnored();
		bool bBlockLook = bHasPossessed && !PC->AController::IsLookInputIgnored();
		if (bAfterPossess && !(bBlockMove && bBlockLook))
		{
			// The game's possession events have run since the reset, and may have locked input. Find
			// out whether the reset works: the engine skips it for input that a cinematic blocks, and
			// a game class can override it.
			const FInputLocks Locks = TakeInputLocks(*PC);
			AddInputLocks(*PC, { 1, 1 });
			PC->ResetIgnoreInputFlags();
			const bool bIsMoveResettable = !PC->AController::IsMoveInputIgnored();
			const bool bIsLookResettable = !PC->AController::IsLookInputIgnored();
			TakeInputLocks(*PC);
			AddInputLocks(*PC, Locks);

			bBlockMove = HasPossessionResetBlock(Locks.Move, bIsMoveResettable, bWasInCinematicMode, PC->bCinematicMode);
			bBlockLook = HasPossessionResetBlock(Locks.Look, bIsLookResettable, bWasInCinematicMode, PC->bCinematicMode);
		}

		// Input that is no longer ignored although nothing has reset it was given back by the game. The
		// end of the transition must not take back the block again: that would release a lock the game
		// sets from now on. (Ask the controller's own version too: a game class may count for itself.)
		if (bBlockMove)
		{
			PC->SetIgnoreMoveInput(true);
			bHasBlockedMoveInput = true;
		}
		else if (!PC->AController::IsMoveInputIgnored() && !PC->IsMoveInputIgnored())
		{
			bHasBlockedMoveInput = false;
		}
		if (bBlockLook)
		{
			PC->SetIgnoreLookInput(true);
			bHasBlockedLookInput = true;
		}
		else if (!PC->AController::IsLookInputIgnored() && !PC->IsLookInputIgnored())
		{
			bHasBlockedLookInput = false;
		}
	}
	bWasInCinematicMode = PC->bCinematicMode;

	// Hide each HUD once. Remember whether it was visible, so that UnblockInput does not show what
	// the game has hidden.
	AHUD* HUD = PC->GetHUD();
	if (HUD && HUD != InputBlockedHUD.Get())
	{
		InputBlockedHUD = HUD;
		bHasHiddenHUD = HUD->bShowHUD;
		if (bHasHiddenHUD)
		{
			HUD->bShowHUD = false;
			PC->SetVirtualJoystickVisibility(false);
		}
	}
}

/** Emergency cleanup: stops the effect, restores player input, stops audio, and resets all state flags. */
void UTransitionManagerSubsystem::ForceClear()
{
	UE_LOG(LogTransitionFX, Warning, TEXT("TransitionFX: Force Clear Executed."));

	if (SequencePlayer)
	{
		SequencePlayer->Reset();
	}

	// A level transition must not open its level or fade in on the next level load after a
	// force clear.
	CancelPendingLevelTransition();

	CleanupAndPoolCurrentEffect();

	UnblockInput();
	StopAndClearAudio();

	// Reset Flags
	++TransitionSerial;
	bIsTransitionActive = false;
	bHasCompleted = false;
	bAutoStopOnReverseComplete = false;
	bShouldHoldAtMax = false;
	bIsHolding = false;
	bIsCoveringScreen = false;
	bIsInverted = false;
	CurrentPreset = nullptr;
	CurrentProgress = 0.0f;
}

/** Returns true if the completion event has been fired for the current transition. */
bool UTransitionManagerSubsystem::IsCurrentTransitionFinished() const
{
	return bHasCompleted;
}

/** Returns the current raw (pre-easing) progress value in the range [0.0, 1.0]. */
float UTransitionManagerSubsystem::GetCurrentProgress() const
{
	return CurrentProgress;
}

/** Always true: Tick checks for the pause itself (see IsFrozenByPause). */
bool UTransitionManagerSubsystem::IsTickableWhenPaused() const
{
	return true;
}

/**
 * Returns true while the game is paused and the current preset does not play in a paused game. The
 * fade-out of a level transition always plays, because the level only opens once it has finished.
 *
 * The engine does not make this check: a tickable object without a world (this subsystem does not
 * override GetTickableGameObjectWorld, which keeps it on undilated time) also ticks while paused.
 */
bool UTransitionManagerSubsystem::IsFrozenByPause() const
{
	if (CurrentPreset->bTickWhenPaused || bIsLevelFadeOutPending)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	return World && World->IsPaused();
}

/** Returns the stat ID used for profiling this tickable object. */
TStatId UTransitionManagerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTransitionManagerSubsystem, STATGROUP_Tickables);
}

/** Starts a transition on behalf of the game: a running sequence is cancelled first. */
void UTransitionManagerSubsystem::StartTransition(UTransitionPreset* Preset, ETransitionMode Mode, float PlaySpeed, bool bInvert, bool bHoldAtMax, FTransitionParameters OverrideParams)
{
	if (IsSequencePlaying())
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("StartTransition called while a sequence is playing. Cancelling sequence."));
		StopSequence();
	}

	BeginTransition(Preset, Mode, PlaySpeed, bInvert, bHoldAtMax, MoveTemp(OverrideParams), /*bIsSequenceStep=*/false);
}

/**
 * Begins a new transition: stops any active one, creates or reuses an effect from the pool,
 * initializes audio, blocks input if configured, and broadcasts OnTransitionStarted.
 */
void UTransitionManagerSubsystem::BeginTransition(UTransitionPreset* Preset, ETransitionMode Mode, float PlaySpeed, bool bInvert, bool bHoldAtMax, FTransitionParameters OverrideParams, bool bIsSequenceStep)
{
	if (!Preset || !Preset->IsPlayable())
	{
		if (!Preset || !Preset->TransitionMaterial)
		{
			UE_LOG(LogTransitionFX, Error, TEXT("TransitionFX: Invalid Preset or Material is missing!"));
		}
		else
		{
			// Without an effect class nothing would be rendered, yet the transition would still
			// tick, block input and fire its events.
			UE_LOG(LogTransitionFX, Error, TEXT("TransitionFX: Preset '%s' has no EffectClass. Set it to PostProcessTransitionEffect or WidgetTransitionEffect."), *Preset->GetName());
		}
		ForceClear();
		return;
	}

	// Apply the preset's default transition color unless the caller already
	// supplied an explicit color override (call-site overrides always win).
	if (Preset->bOverrideTransitionColor && !OverrideParams.VectorParams.Contains(TransitionFXConfig::ColorParamName))
	{
		OverrideParams.VectorParams.Add(TransitionFXConfig::ColorParamName, Preset->TransitionColor);
	}

	// Hot-swap path: between the steps of a sequence, keep the previous effect
	// rendering until the new one is initialized so no frame exposes the
	// background between steps.
	const bool bHotSwap = bIsSequenceStep && bIsTransitionActive && CurrentEffect;

	if (bHotSwap)
	{
		// Audio switches immediately; visual continuity is what matters.
		StopAndClearAudio();
	}
	else
	{
		// Stop any existing transition (tears down the effect volume). This also removes an
		// effect kept covering the screen; the new effect is created in this same frame, so
		// no frame exposes the background.
		if (bIsTransitionActive || bIsCoveringScreen)
		{
			EndTransition();
		}

		// Ensure previous audio is stopped.
		StopAndClearAudio();
	}

	++TransitionSerial;
	CurrentPreset = Preset;
	CurrentMode = Mode;
	CurrentPlaySpeed = FMath::Max(0.01f, PlaySpeed);
	bShouldHoldAtMax = bHoldAtMax;
	bIsHolding = false;
	bIsInverted = bInvert;
	bIsTransitionActive = true;
	bAutoStopOnReverseComplete = true;
	bHasCompleted = false;
	PlaybackStartFrame = GFrameCounter;

	if (CurrentMode == ETransitionMode::Forward)
	{
		CurrentProgress = 0.0f;
		PreviousEasedProgress = 0.0f;
	}
	else
	{
		CurrentProgress = 1.0f;
		PreviousEasedProgress = 1.0f;
	}

	// Reset threshold fired flags
	for (int32 i = 0; i < ThresholdFired.Num(); ++i)
	{
		ThresholdFired[i] = false;
	}

	PlayTransitionSound(Preset);

	// Create Effect
	UWorld* World = GetWorld();
	if (Preset->EffectClass && World)
	{
		// In the hot-swap path, prefer reusing the existing instance when its class
		// matches. Re-running Initialize swaps the DynamicMaterial on the already-spawned
		// PostProcessVolume, producing a seamless frame-to-frame handoff.
		const bool bCanReuseExistingEffect = bHotSwap
			&& CurrentEffect
			&& CurrentEffect.GetObject()
			&& CurrentEffect.GetObject()->GetClass() == Preset->EffectClass;

		if (bCanReuseExistingEffect)
		{
			SetupEffect(CurrentEffect, World, Preset, bInvert, OverrideParams);
		}
		else
		{
			// Hot-swap with differing classes: hold on to the old effect until the new
			// one is fully initialized, then tear down the old one so both rendered
			// simultaneously for a single frame rather than leaving a gap.
			const TScriptInterface<ITransitionEffect> PendingOldEffect = bHotSwap ? CurrentEffect : TScriptInterface<ITransitionEffect>();

			CurrentEffect = AcquireEffect(Preset->EffectClass);
			if (CurrentEffect)
			{
				SetupEffect(CurrentEffect, World, Preset, bInvert, OverrideParams);
			}

			// New effect is in place; safe to dispose of the previous one.
			if (PendingOldEffect)
			{
				ReleaseEffect(PendingOldEffect);
			}
		}
	}

	// The previous step of a sequence may have blocked input for this one, which does not want it.
	if (CurrentPreset->bAutoBlockInput)
	{
		BlockInput();
	}
	else
	{
		UnblockInput();
	}

	OnTransitionStarted.Broadcast();
}

/** Releases a held transition, allowing it to proceed to completion. */
void UTransitionManagerSubsystem::ReleaseHold()
{
	if (bIsHolding)
	{
		bIsHolding = false;
		bShouldHoldAtMax = false;
	}
	else
	{
		// Even if not currently holding, ensure we don't hold in the future for this transition
		bShouldHoldAtMax = false;
	}
}

/** Updates the playback speed multiplier, clamped to a minimum of 0.01. */
void UTransitionManagerSubsystem::SetPlaySpeed(float PlaySpeed)
{
	CurrentPlaySpeed = FMath::Max(0.01f, PlaySpeed);
}

/** Switches the current transition to reverse mode, progressing from 1.0 back to 0.0. */
void UTransitionManagerSubsystem::ReverseTransition(bool bAutoStop)
{
	if (!CurrentPreset)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("ReverseTransition called with null preset."));
		return;
	}

	// Also resumes a completed transition whose effect is still covering the screen.
	CurrentMode = ETransitionMode::Reverse;
	bAutoStopOnReverseComplete = bAutoStop;
	bHasCompleted = false;
	bIsCoveringScreen = false;
	bIsTransitionActive = true;
	PlaybackStartFrame = GFrameCounter;
}

/** Inverts the current transition's mask and replays forward (0 to 1). */
void UTransitionManagerSubsystem::InvertTransition(bool bAutoComplete)
{
	if (!CurrentPreset)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("InvertTransition called with null preset."));
		return;
	}

	// Toggle invert state
	bIsInverted = !bIsInverted;
	if (CurrentEffect)
	{
		CurrentEffect->SetInvert(bIsInverted);

		// Apply the restart progress right away. Otherwise, when called after this frame's
		// Tick (e.g. from an OnTransitionCompleted handler), the flipped mask would render
		// for one frame at the old progress (1.0) and briefly expose the scene.
		CurrentEffect->UpdateProgress(EaseProgress(0.0f));
	}

	// Reactivate transition in forward mode with inverted mask
	++TransitionSerial;
	CurrentMode = ETransitionMode::Forward;
	CurrentProgress = 0.0f;
	PreviousEasedProgress = 0.0f;
	bShouldHoldAtMax = !bAutoComplete;
	bIsHolding = false;
	bHasCompleted = false;
	bIsCoveringScreen = false;
	bIsTransitionActive = true;
	PlaybackStartFrame = GFrameCounter;
}

/** Stops the active transition on behalf of the game. The transition of a sequence stops the whole sequence. */
void UTransitionManagerSubsystem::StopTransition()
{
	if (SequencePlayer)
	{
		SequencePlayer->Reset();
	}

	EndTransition();
}

/**
 * Ends the active transition (or removes an effect kept covering the screen): cleans up
 * the effect, stops audio, restores input, and resets state. Cancels a level transition
 * whose fade-out has not completed yet.
 */
void UTransitionManagerSubsystem::EndTransition()
{
	// Stopping the fade-out of a level transition before it completes (directly, or through
	// StartTransition replacing it) cancels the level transition; otherwise the next transition
	// to complete would open the stale level. Once the fade-out has completed, the level is
	// being opened (bIsLevelOpenQueued), and stopping its covering effect (e.g. from
	// OnWorldCleanup during that level travel) must keep the auto-reverse fade-in.
	if (bIsLevelFadeOutPending)
	{
		CancelPendingLevelTransition();
	}

	if (!bIsTransitionActive && !bIsCoveringScreen)
	{
		return;
	}

	++TransitionSerial;

	StopAndClearAudio();
	CleanupAndPoolCurrentEffect();
	UnblockInput();

	bIsTransitionActive = false;
	// bHasCompleted preserved — reset by StartTransition() / ReverseTransition() / ForceClear()
	bShouldHoldAtMax = false;
	bIsHolding = false;
	bIsCoveringScreen = false;
	bIsInverted = false;
	CurrentPreset = nullptr;
}

/** Keeps a completed transition's effect on screen if it ends covering the screen; otherwise stops it. */
void UTransitionManagerSubsystem::FinishCompletedTransition()
{
	if (!bIsTransitionActive)
	{
		return;
	}

	if (!bHasCompleted || !EndsCoveringScreen())
	{
		EndTransition();
		return;
	}

	// Stopping now would remove the effect and expose the scene right after a fade-out.
	// Stop ticking instead, but keep the effect (at full coverage), the preset, input
	// blocking and the transition sound until the next StartTransition replaces the effect
	// in the same frame, ReverseTransition / InvertTransition resume from it, or
	// StopTransition / ForceClear / level travel remove it.
	bIsTransitionActive = false;
	bIsCoveringScreen = true;
	bShouldHoldAtMax = false;
	bIsHolding = false;
}

/** Forward without Invert ends at full coverage, and so does Reverse with Invert. */
bool UTransitionManagerSubsystem::EndsCoveringScreen() const
{
	return (CurrentMode == ETransitionMode::Forward) != bIsInverted;
}

/**
 * Level travel destroys the world that a PostProcess effect's volume lives in. Let go of it, so that
 * the effect does not keep references into the old world.
 */
void UTransitionManagerSubsystem::OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	if (!World || World != GetWorld())
	{
		return;
	}

	// This travel has overtaken a level transition that had not opened its level yet. Its fade-in
	// stays prepared, for the level that loads instead.
	bIsLevelFadeOutPending = false;
	bIsLevelOpenQueued = false;
	PendingLevelName = NAME_None;

	if (bIsCoveringScreen)
	{
		StopTransition();
	}
	else if (UPostProcessTransitionEffect* Effect = bIsTransitionActive ? Cast<UPostProcessTransitionEffect>(CurrentEffect.GetObject()) : nullptr)
	{
		// The transition goes on unseen, so that it still completes and code waiting for that
		// goes on. There is no reason to block input in the new level then. A widget effect belongs
		// to the viewport and stays visible.
		Effect->Cleanup();
		UnblockInput();
	}
}

/** Registers a progress threshold value, clamped to [0.0, 1.0]. */
void UTransitionManagerSubsystem::AddProgressThreshold(float Threshold)
{
	ProgressThresholds.Add(FMath::Clamp(Threshold, 0.0f, 1.0f));
	ThresholdFired.Add(false);
}

/** Removes all registered progress thresholds. */
void UTransitionManagerSubsystem::ClearProgressThresholds()
{
	ProgressThresholds.Empty();
	ThresholdFired.Empty();
}

/** Returns true if any transition is currently active. */
bool UTransitionManagerSubsystem::IsTransitionPlaying() const
{
	return bIsTransitionActive;
}

// --- Sequence API (playback delegated to UTransitionSequencePlayer) ---

/**
 * Starts playing a transition sequence. Validates the sequence, stops any
 * currently playing transition or sequence, then forwards playback to the
 * lazily created UTransitionSequencePlayer. A null or empty sequence is a
 * no-op (with a warning log).
 */
void UTransitionManagerSubsystem::PlaySequence(UTransitionSequence* Sequence)
{
	if (!Sequence)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("PlaySequence: Null sequence provided."));
		return;
	}

	if (Sequence->Entries.Num() == 0)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("PlaySequence: Sequence '%s' has no entries."), *Sequence->GetName());
		return;
	}

	// Sequences and level transitions are mutually exclusive: refuse if a level
	// transition (or auto-reverse plan) is pending. bAutoReverseOnLevelLoad is
	// the authoritative in-flight flag — it is cleared in OnPostLoadMapWithWorld,
	// or by CancelPendingLevelTransition when the level transition is cancelled.
	if (bAutoReverseOnLevelLoad)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("PlaySequence: A level transition is pending. Sequences cannot run during level transitions. Ignoring."));
		return;
	}

	// Stop any existing transition/sequence cleanly (including an effect kept covering the screen).
	if (IsSequencePlaying())
	{
		StopSequence();
	}
	else if (bIsTransitionActive || bIsCoveringScreen)
	{
		StopTransition();
	}

	if (!SequencePlayer)
	{
		SequencePlayer = NewObject<UTransitionSequencePlayer>(this);
	}

	SequencePlayer->Play(Sequence);
}

/** Stops the currently playing sequence (if any) and the underlying transition. OnSequenceCompleted is not broadcast. */
void UTransitionManagerSubsystem::StopSequence()
{
	if (IsSequencePlaying())
	{
		StopTransition();
	}
}

/** Returns true while a sequence is in progress. */
bool UTransitionManagerSubsystem::IsSequencePlaying() const
{
	return SequencePlayer && SequencePlayer->IsPlaying();
}

/** Returns the index of the currently playing entry, or -1. */
int32 UTransitionManagerSubsystem::GetCurrentSequenceStep() const
{
	return SequencePlayer ? SequencePlayer->GetCurrentStep() : INDEX_NONE;
}
