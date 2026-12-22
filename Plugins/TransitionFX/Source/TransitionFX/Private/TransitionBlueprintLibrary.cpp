// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#include "TransitionBlueprintLibrary.h"
#include "Engine/GameInstance.h"
#include "Engine/LatentActionManager.h"
#include "LatentActions.h"
#include "TransitionFXConfig.h"
#include "TransitionFXEasing.h"
#include "TransitionManagerSubsystem.h"
#include "TransitionSequence.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TransitionPreset.h"
#include "TransitionFX.h"

/**
 * Base of the latent actions below: holds the node's output link and the transition manager it
 * waits on, and fires the output once Poll returns true. A null manager finishes on the first update.
 */
class FTransitionLatentActionBase : public FPendingLatentAction
{
public:
	FTransitionLatentActionBase(const FLatentActionInfo& InLatentInfo, UTransitionManagerSubsystem* InManager)
		: ExecutionFunction(InLatentInfo.ExecutionFunction)
		, OutputLink(InLatentInfo.Linkage)
		, CallbackTarget(InLatentInfo.CallbackTarget)
		, Manager(InManager)
	{
	}

	virtual void UpdateOperation(FLatentResponse& Response) override
	{
		Response.FinishAndTriggerIf(Poll(), ExecutionFunction, OutputLink, CallbackTarget);
	}

protected:
	/** Called on every update while the action is pending. Returning true finishes the action and fires the node's output. */
	virtual bool Poll() = 0;

	FName ExecutionFunction;
	int32 OutputLink;
	FWeakObjectPtr CallbackTarget;
	TWeakObjectPtr<UTransitionManagerSubsystem> Manager;
};

/**
 * Latent action that polls the transition manager and completes when the current
 * transition finishes, stops without finishing, or the manager becomes invalid.
 */
class FTransitionLatentAction : public FTransitionLatentActionBase
{
public:
	using FTransitionLatentActionBase::FTransitionLatentActionBase;

#if WITH_EDITOR
	virtual FString GetDescription() const override
	{
		return TEXT("Waiting for transition...");
	}
#endif

protected:
	virtual bool Poll() override
	{
		if (!Manager.IsValid())
		{
			return true;
		}

		// If we're done (finished hold phase or fully completed), we trigger.
		// Safety: a transition that is no longer playing without having completed was
		// stopped (StopTransition / ForceClear) or failed to start, and will never
		// complete, so stop waiting to avoid hanging the Blueprint.
		return Manager->IsCurrentTransitionFinished() || !Manager->IsTransitionPlaying();
	}
};

/**
 * Latent action that starts a fade-out transition, waits for it to finish,
 * then opens the specified level. Prepares auto-reverse for the new level.
 */
class FOpenLevelTransitionLatentAction : public FTransitionLatentActionBase
{
public:
	/**
	 * Starts the fade-out unless bInOpenWithoutTransition is set (no playable preset was available),
	 * in which case the level is opened on the first update without a transition.
	 */
	FOpenLevelTransitionLatentAction(const FLatentActionInfo& InLatentInfo, UTransitionManagerSubsystem* InManager, FName InLevelName, UTransitionPreset* Preset, float Duration, const UObject* InWorldContextObject, bool bInOpenWithoutTransition)
		: FTransitionLatentActionBase(InLatentInfo, InManager)
		, LevelName(InLevelName)
		, WorldContextObject(InWorldContextObject)
		, bOpenWithoutTransition(bInOpenWithoutTransition)
	{
		if (Manager.IsValid() && !bOpenWithoutTransition)
		{
			// Prepare Auto Reverse for the NEXT level and start the Fade Out (Forward, Invert=False).
			// This action opens the level itself, so the subsystem does not bind its own OpenLevel.
			Manager->StartLevelFadeOut(LevelName, Preset, Duration, /*bOpenLevelWhenFadedOut=*/false);
		}
	}

#if WITH_EDITOR
	virtual FString GetDescription() const override
	{
		return FString::Printf(TEXT("Opening Level %s after transition..."), *LevelName.ToString());
	}
#endif

protected:
	virtual bool Poll() override
	{
		if (bOpenWithoutTransition)
		{
			// Open the level here, as the transition path does, so Completed fires before travel
			// tears down this world.
			OpenLevel();
			return true;
		}

		if (!Manager.IsValid())
		{
			return true;
		}

		// The fade-out was stopped, replaced by another transition or force-cleared, which
		// cancelled the level transition (including the auto-reverse fade-in), or another
		// level transition has taken over.
		if (!Manager->bIsLevelFadeOutPending || Manager->PendingLevelName != LevelName)
		{
			UE_LOG(LogTransitionFX, Warning, TEXT("OpenLevelWithTransitionAndWait: Transition stopped or replaced before it completed. Aborting level load."));
			return true;
		}

		// If transition finished (reached 1.0), we trigger OpenLevel
		if (Manager->IsCurrentTransitionFinished())
		{
			// The level is being opened: keep the auto-reverse fade-in prepared for it.
			Manager->bIsLevelFadeOutPending = false;
			OpenLevel();
			return true;
		}

		// Safety: If transition was stopped manually, we should abort to avoid hanging
		if (!Manager->IsTransitionPlaying())
		{
			UE_LOG(LogTransitionFX, Warning, TEXT("OpenLevelWithTransitionAndWait: Transition stopped manually. Aborting level load."));
			Manager->CancelPendingLevelTransition();
			return true;
		}

		return false;
	}

private:
	void OpenLevel() const
	{
		if (const UObject* WorldContext = WorldContextObject.Get())
		{
			UGameplayStatics::OpenLevel(WorldContext, LevelName);
		}
	}

	FName LevelName;
	TWeakObjectPtr<const UObject> WorldContextObject;
	bool bOpenWithoutTransition = false;
};

/**
 * Latent action that polls the transition manager and completes when the
 * currently playing sequence finishes or the manager becomes invalid.
 */
class FTransitionSequenceLatentAction : public FTransitionLatentActionBase
{
public:
	using FTransitionLatentActionBase::FTransitionLatentActionBase;

#if WITH_EDITOR
	virtual FString GetDescription() const override
	{
		return TEXT("Waiting for transition sequence...");
	}
#endif

protected:
	virtual bool Poll() override
	{
		return !Manager.IsValid() || !Manager->IsSequencePlaying();
	}
};

namespace
{
	/** What a latent node needs to start, from BeginLatentNode. */
	struct FLatentNodeContext
	{
		/** The world's latent action manager. Null when the call must be ignored: there is no world, or this node already has a pending action. */
		FLatentActionManager* LatentActions = nullptr;

		/** The transition manager. Null when the world has no GameInstance (e.g. an editor world); the node then finishes on its first update. */
		UTransitionManagerSubsystem* Manager = nullptr;
	};

	/** Resolves the world, the latent action manager and the transition manager for a latent node of action type TAction. */
	template <typename TAction>
	FLatentNodeContext BeginLatentNode(const UObject* WorldContextObject, const FLatentActionInfo& LatentInfo)
	{
		FLatentNodeContext Context;

		UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
		if (!World)
		{
			return Context;
		}

		FLatentActionManager& LatentActions = World->GetLatentActionManager();
		if (LatentActions.FindExistingAction<TAction>(LatentInfo.CallbackTarget, LatentInfo.UUID) != nullptr)
		{
			return Context;
		}

		Context.LatentActions = &LatentActions;
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			Context.Manager = GameInstance->GetSubsystem<UTransitionManagerSubsystem>();
		}
		return Context;
	}

	/** Registers an action of type TAction that finishes on its first update, so a node that cannot play does not hang. */
	template <typename TAction>
	void FinishLatentNode(const UObject* WorldContextObject, const FLatentActionInfo& LatentInfo)
	{
		const FLatentNodeContext Context = BeginLatentNode<TAction>(WorldContextObject, LatentInfo);
		if (Context.LatentActions)
		{
			Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new TAction(LatentInfo, nullptr));
		}
	}

	void WarnNoManager(const TCHAR* NodeName)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("%s: The world has no GameInstance, so there is no TransitionManagerSubsystem. Finishing without playing."), NodeName);
	}

	/** Body of PlayTransitionAndWait, shared with the nodes that forward to it. NodeName is the node that warnings name. */
	void StartTransitionAndWait(const UObject* WorldContextObject, UTransitionPreset* Preset, ETransitionMode Mode, float PlaySpeed, bool bInvert, const FTransitionParameters& OverrideParams, const FLatentActionInfo& LatentInfo, const TCHAR* NodeName)
	{
		const FLatentNodeContext Context = BeginLatentNode<FTransitionLatentAction>(WorldContextObject, LatentInfo);
		if (!Context.LatentActions)
		{
			return;
		}

		if (Context.Manager)
		{
			Context.Manager->StartTransition(Preset, Mode, PlaySpeed, bInvert, false, OverrideParams);
		}
		else
		{
			WarnNoManager(NodeName);
		}

		Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new FTransitionLatentAction(LatentInfo, Context.Manager));
	}
}

/** Starts a transition and registers a latent action that completes when the transition finishes. */
void UTransitionBlueprintLibrary::PlayTransitionAndWait(const UObject* WorldContextObject, UTransitionPreset* Preset, ETransitionMode Mode, float PlaySpeed, bool bInvert, FTransitionParameters OverrideParams, struct FLatentActionInfo LatentInfo)
{
	StartTransitionAndWait(WorldContextObject, Preset, Mode, PlaySpeed, bInvert, OverrideParams, LatentInfo, TEXT("PlayTransitionAndWait"));
}

/** Selects a random preset from the array and plays it like PlayTransitionAndWait. */
void UTransitionBlueprintLibrary::PlayRandomTransitionAndWait(const UObject* WorldContextObject, const TArray<UTransitionPreset*>& Presets, ETransitionMode Mode, float PlaySpeed, bool bInvert, FTransitionParameters OverrideParams, struct FLatentActionInfo LatentInfo)
{
	if (Presets.IsEmpty())
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("PlayRandomTransitionAndWait: Presets array is empty."));

		// Finish immediately to prevent hanging
		FinishLatentNode<FTransitionLatentAction>(WorldContextObject, LatentInfo);
		return;
	}

	int32 Index = FMath::RandRange(0, Presets.Num() - 1);
	UTransitionPreset* SelectedPreset = Presets[Index];

	if (!SelectedPreset)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("PlayRandomTransitionAndWait: Selected preset at index %d is null."), Index);

		// Finish immediately to prevent hanging
		FinishLatentNode<FTransitionLatentAction>(WorldContextObject, LatentInfo);
		return;
	}

	StartTransitionAndWait(WorldContextObject, SelectedPreset, Mode, PlaySpeed, bInvert, OverrideParams, LatentInfo, TEXT("PlayRandomTransitionAndWait"));
}

/** Maps a linear alpha value through the specified easing function (see TransitionFXEasing::Apply). */
float UTransitionBlueprintLibrary::ApplyEasing(float Alpha, ETransitionEasing EasingType, const UCurveFloat* CustomCurve)
{
	return TransitionFXEasing::Apply(Alpha, EasingType, CustomCurve);
}

/** Retrieves the TransitionManagerSubsystem from the world context. Returns nullptr on failure. */
UTransitionManagerSubsystem* UTransitionBlueprintLibrary::GetTransitionManager(const UObject* WorldContextObject)
{
	if (UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull))
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			return GameInstance->GetSubsystem<UTransitionManagerSubsystem>();
		}
	}
	return nullptr;
}

/** Queries the transition manager subsystem to check if any transition is active. */
bool UTransitionBlueprintLibrary::IsAnyTransitionPlaying(const UObject* WorldContextObject)
{
	if (UTransitionManagerSubsystem* Manager = GetTransitionManager(WorldContextObject))
	{
		return Manager->IsTransitionPlaying();
	}
	return false;
}

/** Convenience function to fade the screen to black (forward direction). */
void UTransitionBlueprintLibrary::QuickFadeToBlack(const UObject* WorldContextObject, float Duration)
{
	if (UTransitionManagerSubsystem* Manager = GetTransitionManager(WorldContextObject))
	{
		Manager->PlayQuickFade(Duration, ETransitionMode::Forward);
	}
}

/** Convenience function to fade the screen from black (reverse direction). */
void UTransitionBlueprintLibrary::QuickFadeFromBlack(const UObject* WorldContextObject, float Duration)
{
	if (UTransitionManagerSubsystem* Manager = GetTransitionManager(WorldContextObject))
	{
		Manager->PlayQuickFade(Duration, ETransitionMode::Reverse);
	}
}

/** Delegates to the manager subsystem to perform a "Fade Out -> Open Level -> Fade In" sequence. */
void UTransitionBlueprintLibrary::OpenLevelWithTransition(const UObject* WorldContextObject, FName LevelName, UTransitionPreset* Preset, float Duration)
{
	if (UTransitionManagerSubsystem* Manager = GetTransitionManager(WorldContextObject))
	{
		Manager->OpenLevelWithTransition(WorldContextObject, LevelName, Preset, Duration);
	}
}

/** Starts a fade-out, opens the level when done, and completes the latent action. Falls back to default preset if null. */
void UTransitionBlueprintLibrary::OpenLevelWithTransitionAndWait(const UObject* WorldContextObject, FName LevelName, UTransitionPreset* Preset, float Duration, struct FLatentActionInfo LatentInfo)
{
	const FLatentNodeContext Context = BeginLatentNode<FOpenLevelTransitionLatentAction>(WorldContextObject, LatentInfo);
	if (!Context.LatentActions)
	{
		return;
	}

	UTransitionManagerSubsystem* Manager = Context.Manager;
	if (!Manager)
	{
		WarnNoManager(TEXT("OpenLevelWithTransitionAndWait"));
		Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new FOpenLevelTransitionLatentAction(LatentInfo, nullptr, LevelName, nullptr, Duration, WorldContextObject, /*bInOpenWithoutTransition=*/false));
		return;
	}

	if (!Preset)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("OpenLevelWithTransitionAndWait: Null Preset provided. Falling back to default fade."));
		Preset = Manager->GetDefaultFadePreset();
	}

	// Without a playable preset the fade-out could never start, so open the level without a
	// transition. The latent action opens it on its first update and fires Completed in that
	// same update; calling OpenLevel here instead would travel at the start of the next frame,
	// before the action is ever polled, and Completed would never fire.
	if (!Preset || !Preset->IsPlayable())
	{
		UE_LOG(LogTransitionFX, Error, TEXT("OpenLevelWithTransitionAndWait: No playable preset (the default fade preset could not be loaded, or the preset has no TransitionMaterial or EffectClass). Opening '%s' without a transition."), *LevelName.ToString());
		Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new FOpenLevelTransitionLatentAction(LatentInfo, nullptr, LevelName, nullptr, Duration, WorldContextObject, /*bInOpenWithoutTransition=*/true));
		return;
	}

	Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new FOpenLevelTransitionLatentAction(LatentInfo, Manager, LevelName, Preset, Duration, WorldContextObject, /*bInOpenWithoutTransition=*/false));
}

/**
 * Starts a transition sequence and registers a latent action that completes
 * when the sequence finishes. If Sequence is null or has no entries, the
 * latent action finishes on the next poll to avoid hanging Blueprints.
 */
void UTransitionBlueprintLibrary::PlaySequenceAndWait(const UObject* WorldContextObject, UTransitionSequence* Sequence, struct FLatentActionInfo LatentInfo)
{
	const FLatentNodeContext Context = BeginLatentNode<FTransitionSequenceLatentAction>(WorldContextObject, LatentInfo);
	if (!Context.LatentActions)
	{
		return;
	}

	if (!Sequence || Sequence->Entries.Num() == 0)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("PlaySequenceAndWait: Sequence is null or empty. Finishing immediately."));
		// Passing nullptr causes FTransitionSequenceLatentAction to finish on its first update.
		Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new FTransitionSequenceLatentAction(LatentInfo, nullptr));
		return;
	}

	if (Context.Manager)
	{
		Context.Manager->PlaySequence(Sequence);
	}
	else
	{
		WarnNoManager(TEXT("PlaySequenceAndWait"));
	}

	Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new FTransitionSequenceLatentAction(LatentInfo, Context.Manager));
}

/** Converts duration to play speed and plays the preset like PlayTransitionAndWait. */
void UTransitionBlueprintLibrary::PlayTransitionAndWaitWithDuration(const UObject* WorldContextObject, UTransitionPreset* Preset, ETransitionMode Mode, float Duration, bool bInvert, FTransitionParameters OverrideParams, struct FLatentActionInfo LatentInfo)
{
	if (!Preset)
	{
		// Unlike PlayTransitionAndWait, a null preset does not reach StartTransition (which would
		// force-clear the current transition): the node just finishes.
		UE_LOG(LogTransitionFX, Warning, TEXT("PlayTransitionAndWaitWithDuration called with null preset."));
		FinishLatentNode<FTransitionLatentAction>(WorldContextObject, LatentInfo);
		return;
	}

	const float PlaySpeed = TransitionFXConfig::CalculatePlaySpeed(Preset->DefaultDuration, Duration);
	StartTransitionAndWait(WorldContextObject, Preset, Mode, PlaySpeed, bInvert, OverrideParams, LatentInfo, TEXT("PlayTransitionAndWaitWithDuration"));
}
