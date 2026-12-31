#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputLockTestTypes.generated.h"

/** Pawn of the input lock tests. Runs a hook where a game would handle the pawn's Event Restarted. */
UCLASS(NotBlueprintable, NotPlaceable, HideDropdown)
class AInputLockTestPawn : public APawn
{
	GENERATED_BODY()

public:
	static TFunction<void(APlayerController&)> OnRestarted;

	virtual void NotifyRestarted() override;
};

/** Player controller of the input lock tests. Shows the ignore-input counters, which the engine keeps protected. */
UCLASS(NotBlueprintable, NotPlaceable, HideDropdown)
class AInputLockTestController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Runs where a game would handle the controller's Event On Possess. */
	static TFunction<void(APlayerController&)> OnPossessed;

	/** Makes this a controller of a game that keeps its input locks across possessions. */
	bool bKeepLocksOnPossess = false;

	int32 GetNumMoveLocks() const { return IgnoreMoveInput; }
	int32 GetNumLookLocks() const { return IgnoreLookInput; }

	/** Replaces the player's pawn by a new one, or possesses the same pawn once more. */
	void Respawn(bool bKeepPawn);

	/** Lets a network client ask the server for a respawn. */
	UFUNCTION(Server, Reliable)
	void ServerRespawn(bool bKeepPawn);

	virtual void ResetIgnoreInputFlags() override;

protected:
	virtual void OnPossess(APawn* InPawn) override;
};

UCLASS(NotBlueprintable, NotPlaceable, HideDropdown)
class AInputLockTestGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AInputLockTestGameMode();
};
