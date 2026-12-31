// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#include "TransitionSequencePlayer.h"
#include "TransitionManagerSubsystem.h"
#include "TransitionSequence.h"
#include "TransitionFXConfig.h"
#include "TransitionFX.h"

/** Returns the owning subsystem (this player's Outer). */
UTransitionManagerSubsystem* UTransitionSequencePlayer::GetManager() const
{
	return CastChecked<UTransitionManagerSubsystem>(GetOuter());
}

/** Starts playback from the first entry of an already-validated sequence. */
void UTransitionSequencePlayer::Play(UTransitionSequence* Sequence)
{
	Reset();

	CurrentSequence = Sequence;
	bIsSequencePlaying = true;

	StartSequenceStep(0);
}

/**
 * Begins the entry at StepIndex, handles loop wrap-around / completion, and skips
 * entries whose preset is null or not playable (no TransitionMaterial or EffectClass)
 * with a warning. Skipping advances iteratively — once every
 * entry has been visited without finding a playable preset, the sequence
 * finishes instead of cycling forever.
 */
void UTransitionSequencePlayer::StartSequenceStep(int32 StepIndex)
{
	if (!CurrentSequence || !bIsSequencePlaying)
	{
		return;
	}

	const int32 NumEntries = CurrentSequence->Entries.Num();

	// Entries is Blueprint-writable and can be emptied while a delay is running.
	if (NumEntries == 0)
	{
		FinishSequence();
		return;
	}

	// Iterate rather than recurse over null-preset skips: a looping sequence whose
	// entries are all null would otherwise self-recurse without bound. Each pass
	// visits one slot (wrapping first if needed), so NumEntries + 1 passes
	// guarantee every entry has been checked at least once.
	for (int32 VisitedSlots = 0; VisitedSlots <= NumEntries; ++VisitedSlots)
	{
		// Loop / completion handling when we run off the end.
		if (StepIndex >= NumEntries)
		{
			if (!CurrentSequence->bLoop)
			{
				FinishSequence();
				return;
			}

			CurrentLoopIteration++;

			const int32 LoopCount = CurrentSequence->LoopCount;
			if (LoopCount > 0 && CurrentLoopIteration > LoopCount)
			{
				FinishSequence();
				return;
			}

			StepIndex = 0;
		}

		// A copy, because the handlers of OnSequenceStepChanged can change the array.
		FTransitionSequenceEntry Entry = CurrentSequence->Entries[StepIndex];

		if (!Entry.Preset)
		{
			UE_LOG(LogTransitionFX, Warning, TEXT("PlaySequence: Entry %d has a null preset. Skipping."), StepIndex);
			StepIndex++;
			continue;
		}

		// BeginTransition would reject this preset and ForceClear, aborting the whole sequence.
		if (!Entry.Preset->IsPlayable())
		{
			UE_LOG(LogTransitionFX, Warning, TEXT("PlaySequence: Entry %d's preset '%s' has no TransitionMaterial or EffectClass. Skipping."), StepIndex, *Entry.Preset->GetName());
			StepIndex++;
			continue;
		}

		UTransitionManagerSubsystem* Manager = GetManager();

		CurrentSequenceStep = StepIndex;

		const uint32 Serial = PlaybackSerial;
		Manager->OnSequenceStepChanged.Broadcast(StepIndex);
		if (PlaybackSerial != Serial)
		{
			// A handler has stopped this sequence or started another one.
			return;
		}

		// A handler may have edited the entry it was told about. Use the edit if it can be played.
		if (CurrentSequence->Entries.IsValidIndex(StepIndex))
		{
			const FTransitionSequenceEntry& Edited = CurrentSequence->Entries[StepIndex];
			if (Edited.Preset && Edited.Preset->IsPlayable())
			{
				Entry = Edited;
			}
		}

		const float SafeOverride = FMath::Max(0.0f, Entry.DurationOverride);
		const float TargetDuration = (SafeOverride > 0.0f) ? SafeOverride : Entry.Preset->DefaultDuration;
		const float PlaySpeed = TransitionFXConfig::CalculatePlaySpeed(Entry.Preset->DefaultDuration, TargetDuration);

		Manager->BeginTransition(Entry.Preset, Entry.Mode, PlaySpeed, Entry.bInvert, /*bHoldAtMax=*/false, Entry.OverrideParams, /*bIsSequenceStep=*/true);
		return;
	}

	// Every entry was visited and none has a playable preset.
	UE_LOG(LogTransitionFX, Warning, TEXT("PlaySequence: Sequence '%s' has no playable entries (all presets are null or not playable). Finishing."), *CurrentSequence->GetName());
	FinishSequence();
}

/**
 * Schedules the next entry after the current entry's DelayAfter. The next entry always starts in
 * a later tick, even without a delay, so that each step starts on a fresh tick and the steps
 * cannot recurse.
 */
void UTransitionSequencePlayer::OnStepCompleted()
{
	if (!bIsSequencePlaying || !CurrentSequence)
	{
		return;
	}

	// Entries is Blueprint-writable and may have been shortened since this entry started.
	if (!CurrentSequence->Entries.IsValidIndex(CurrentSequenceStep))
	{
		FinishSequence();
		return;
	}

	DelayRemaining = FMath::Max(0.0f, CurrentSequence->Entries[CurrentSequenceStep].DelayAfter);
	NextSequenceStep = CurrentSequenceStep + 1;
}

/** Counts the delay down on the clock that drives the transitions, and starts the next entry once it is over. */
void UTransitionSequencePlayer::Tick(float DeltaTime)
{
	if (NextSequenceStep == INDEX_NONE)
	{
		return;
	}

	DelayRemaining -= DeltaTime;
	if (DelayRemaining > 0.0f)
	{
		return;
	}

	const int32 StepIndex = NextSequenceStep;
	NextSequenceStep = INDEX_NONE;
	StartSequenceStep(StepIndex);
}

/**
 * Resets playback state, finishes the final step's transition, and broadcasts
 * OnSequenceCompleted. The subsystem skips its usual end-of-transition
 * handling while a sequence is playing to prevent background frames between steps,
 * so the final effect is still active here and must be finished explicitly: it is
 * stopped if the last step ends revealed, or kept covering the screen if it ends covered.
 */
void UTransitionSequencePlayer::FinishSequence()
{
	UTransitionManagerSubsystem* Manager = GetManager();

	Reset();
	Manager->FinishCompletedTransition();
	Manager->OnSequenceCompleted.Broadcast();
}

/** Clears all playback state without touching the underlying transition. */
void UTransitionSequencePlayer::Reset()
{
	CurrentSequence = nullptr;
	CurrentSequenceStep = INDEX_NONE;
	CurrentLoopIteration = 0;
	bIsSequencePlaying = false;
	NextSequenceStep = INDEX_NONE;
	DelayRemaining = 0.0f;
	++PlaybackSerial;
}
