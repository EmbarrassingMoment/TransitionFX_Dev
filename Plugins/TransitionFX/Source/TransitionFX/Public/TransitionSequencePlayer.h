// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TransitionSequencePlayer.generated.h"

class UTransitionManagerSubsystem;
class UTransitionSequence;

/**
 * Internal playback engine for UTransitionSequence assets.
 *
 * Owned by UTransitionManagerSubsystem (its Outer), which remains the public
 * Blueprint-facing API: the subsystem validates and forwards PlaySequence calls
 * here, ticks this player, and reports each completed entry. This player starts
 * the entries through the subsystem and broadcasts the subsystem's sequence
 * delegates (OnSequenceStepChanged / OnSequenceCompleted).
 */
UCLASS()
class TRANSITIONFX_API UTransitionSequencePlayer : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Starts playback from the first entry. The owning subsystem has already
	 * validated the sequence (non-null, non-empty) and stopped any prior
	 * transition or sequence.
	 */
	void Play(UTransitionSequence* Sequence);

	/** Counts down the delay after a completed entry and starts the next entry once it is over. Called by the subsystem's Tick. */
	void Tick(float DeltaTime);

	/** Called by the subsystem when the transition of the current entry has completed. */
	void OnStepCompleted();

	/**
	 * Clears all playback state WITHOUT touching the underlying transition or
	 * broadcasting delegates. The subsystem stops the transition itself.
	 */
	void Reset();

	/** Returns true while a sequence is in progress. */
	bool IsPlaying() const { return bIsSequencePlaying; }

	/** Returns the index of the currently playing entry, or -1 when not playing. */
	int32 GetCurrentStep() const { return bIsSequencePlaying ? CurrentSequenceStep : INDEX_NONE; }

private:
	/** Returns the owning subsystem (this player's Outer). */
	UTransitionManagerSubsystem* GetManager() const;

	/** Begins the entry at StepIndex, or finishes/loops the sequence if out of range. */
	void StartSequenceStep(int32 StepIndex);

	/** Resets playback state, stops the final step's transition, and broadcasts OnSequenceCompleted. */
	void FinishSequence();

	/** The currently playing sequence, or null when no sequence is active. */
	UPROPERTY(Transient)
	TObjectPtr<UTransitionSequence> CurrentSequence = nullptr;

	/** Index of the entry currently playing, or -1 when no sequence is active. */
	int32 CurrentSequenceStep = INDEX_NONE;

	/** Number of completed loop iterations (0 == on the first pass). */
	int32 CurrentLoopIteration = 0;

	/** True while a sequence is in progress. */
	bool bIsSequencePlaying = false;

	/** Index of the entry to start once DelayRemaining has run out, or -1 while an entry is playing. */
	int32 NextSequenceStep = INDEX_NONE;

	/** Seconds left of the completed entry's DelayAfter. */
	float DelayRemaining = 0.0f;

	/** Changes whenever playback starts or ends, so that StartSequenceStep notices a handler that stopped or replaced the sequence. */
	uint32 PlaybackSerial = 0;
};
