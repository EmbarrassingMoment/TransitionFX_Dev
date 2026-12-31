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
 * Latent action that waits for the fade-out of the level transition to LevelName. It completes once
 * the fade-out has finished (the subsystem then opens the level in the same frame, see
 * UTransitionManagerSubsystem::OpenQueuedLevel), and also when the level transition was cancelled or
 * replaced. The subsystem opens the level itself, so the level also opens if the object that called
 * the node is destroyed, or the game is paused, before this action completes.
 */
class FOpenLevelTransitionLatentAction : public FTransitionLatentActionBase
{
public:
	FOpenLevelTransitionLatentAction(const FLatentActionInfo& InLatentInfo, UTransitionManagerSubsystem* InManager, FName InLevelName)
		: FTransitionLatentActionBase(InLatentInfo, InManager)
		, LevelName(InLevelName)
	{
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
		return !Manager.IsValid() || !Manager->bIsLevelFadeOutPending || Manager->PendingLevelName != LevelName;
	}

private:
	FName LevelName;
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

/** Starts the level transition like OpenLevelWithTransition, and completes the latent action when the fade-out is over. */
void UTransitionBlueprintLibrary::OpenLevelWithTransitionAndWait(const UObject* WorldContextObject, FName LevelName, UTransitionPreset* Preset, float Duration, struct FLatentActionInfo LatentInfo)
{
	const FLatentNodeContext Context = BeginLatentNode<FOpenLevelTransitionLatentAction>(WorldContextObject, LatentInfo);
	if (!Context.LatentActions)
	{
		return;
	}

	if (Context.Manager)
	{
		Context.Manager->OpenLevelWithTransition(WorldContextObject, LevelName, Preset, Duration);
	}
	else
	{
		WarnNoManager(TEXT("OpenLevelWithTransitionAndWait"));
	}

	Context.LatentActions->AddNewAction(LatentInfo.CallbackTarget, LatentInfo.UUID, new FOpenLevelTransitionLatentAction(LatentInfo, Context.Manager, LevelName));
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
