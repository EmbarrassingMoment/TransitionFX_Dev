/*
 * Tests of the input block of bAutoBlockInput: it must end with the transition, and must not take a
 * lock of the game with it. They need the game mode below, and run in a game without a window:
 *
 *   UnrealEditor-Cmd.exe <path>/TransitionFX_Dev.uproject
 *     "/Engine/Maps/Entry?game=/Script/TransitionFX_Dev.InputLockTestGameMode"
 *     -game -nullrhi -RenderOffScreen -unattended -nosound -nosplash
 *     -ExecCmds="Automation RunTests TransitionFX.InputLock.Local" -TestExit="Automation Test Queue Empty"
 *
 * As the host of a network game: add ?listen to the map, and -multihome=127.0.0.1 -port=17790.
 * As a network client: leave such a host running without -ExecCmds and -TestExit, use 127.0.0.1:17790
 * as the map of a second process, and run TransitionFX.InputLock.Client.
 */

#include "InputLockTestTypes.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "Misc/AutomationTest.h"
#include "TransitionManagerSubsystem.h"
#include "TransitionPreset.h"

TFunction<void(APlayerController&)> AInputLockTestPawn::OnRestarted;
TFunction<void(APlayerController&)> AInputLockTestController::OnPossessed;

void AInputLockTestPawn::NotifyRestarted()
{
	Super::NotifyRestarted();

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (OnRestarted && PC && PC->IsLocalController())
	{
		OnRestarted(*PC);
	}
}

void AInputLockTestController::Respawn(bool bKeepPawn)
{
	APawn* ReplacedPawn = GetPawn();
	if (ReplacedPawn && !bKeepPawn)
	{
		UnPossess();
		ReplacedPawn->Destroy();
	}
	GetWorld()->GetAuthGameMode()->RestartPlayer(this);
}

void AInputLockTestController::ServerRespawn_Implementation(bool bKeepPawn)
{
	Respawn(bKeepPawn);
}

void AInputLockTestController::ResetIgnoreInputFlags()
{
	if (!bKeepLocksOnPossess)
	{
		Super::ResetIgnoreInputFlags();
	}
}

void AInputLockTestController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (OnPossessed && IsLocalController())
	{
		OnPossessed(*this);
	}
}

AInputLockTestGameMode::AInputLockTestGameMode()
{
	PlayerControllerClass = AInputLockTestController::StaticClass();
	DefaultPawnClass = AInputLockTestPawn::StaticClass();
	HUDClass = AHUD::StaticClass();
}

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags InputLockTestFlags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	/** The running game, and what a game or a player would do in it. */
	struct FInputLockGame
	{
		UWorld* World = nullptr;
		UTransitionManagerSubsystem* TransitionFX = nullptr;
		AInputLockTestController* PC = nullptr;
		UTransitionPreset* Preset = nullptr;

		FInputLockGame()
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World() && Context.OwningGameInstance)
				{
					World = Context.World();
					TransitionFX = Context.OwningGameInstance->GetSubsystem<UTransitionManagerSubsystem>();
					PC = Cast<AInputLockTestController>(Context.OwningGameInstance->GetFirstLocalPlayerController());
					Preset = TransitionFX ? TransitionFX->GetDefaultFadePreset() : nullptr;
				}
			}
		}

		bool IsReady() const
		{
			return TransitionFX && PC && PC->GetPawn() && PC->AcknowledgedPawn == PC->GetPawn() && Preset && Preset->bAutoBlockInput;
		}

		bool IsClient() const { return World && World->GetNetMode() == NM_Client; }

		void Tick(int32 NumTicks = 1) const
		{
			for (int32 i = 0; i < NumTicks; ++i)
			{
				TransitionFX->Tick(0.05f);
			}
		}

		void Start(ETransitionMode Mode) const { TransitionFX->StartTransition(Preset, Mode); }

		/** Plays the current transition to its end. */
		void Finish() const
		{
			for (int32 i = 0; i < 200 && TransitionFX->IsTransitionPlaying(); ++i)
			{
				Tick();
			}
			Tick(2);
		}

		void FadeOut() const { Start(ETransitionMode::Forward); Finish(); }
		void FadeIn() const { Start(ETransitionMode::Reverse); Finish(); }

		void SetGameLock(bool bLock) const
		{
			PC->SetIgnoreMoveInput(bLock);
			PC->SetIgnoreLookInput(bLock);
		}

		/** What a Level Sequence does that disables movement and look input. */
		void SetCinematic(bool bCinematic) const { PC->SetCinematicMode(bCinematic, false, false, true, true); }

		/** Undoes everything a test may have left behind. */
		void Reset() const
		{
			AInputLockTestPawn::OnRestarted = nullptr;
			AInputLockTestController::OnPossessed = nullptr;
			TransitionFX->ForceClear();
			PC->bKeepLocksOnPossess = false;
			SetCinematic(false);
			PC->ResetIgnoreInputFlags();
		}
	};

	void LockInput(APlayerController& PC)
	{
		PC.SetIgnoreMoveInput(true);
		PC.SetIgnoreLookInput(true);
	}

	/** Checks both counters, and that input moves the pawn and turns the view only if they are zero. */
	void ExpectLocks(FAutomationTestBase& Test, const FInputLockGame& Game, const TCHAR* When, int32 NumMoveLocks, int32 NumLookLocks)
	{
		Test.TestEqual(FString::Printf(TEXT("Move locks, %s"), When), Game.PC->GetNumMoveLocks(), NumMoveLocks);
		Test.TestEqual(FString::Printf(TEXT("Look locks, %s"), When), Game.PC->GetNumLookLocks(), NumLookLocks);

		// A pawn asks its controller whether to ignore input.
		APawn* Pawn = Game.PC->GetPawn();
		if (Pawn && Pawn->GetController() == Game.PC)
		{
			Pawn->ConsumeMovementInputVector();
			Pawn->AddMovementInput(FVector::ForwardVector);
			Test.TestEqual(FString::Printf(TEXT("Player can move, %s"), When), !Pawn->GetPendingMovementInputVector().IsZero(), NumMoveLocks == 0);
			Pawn->ConsumeMovementInputVector();
		}

		const FRotator OldInput = Game.PC->RotationInput;
		Game.PC->AddYawInput(1.0f);
		Test.TestEqual(FString::Printf(TEXT("Player can look, %s"), When), Game.PC->RotationInput.Yaw != OldInput.Yaw, NumLookLocks == 0);
		Game.PC->RotationInput = OldInput;
	}

	void ExpectLocks(FAutomationTestBase& Test, const FInputLockGame& Game, const TCHAR* When, int32 NumLocks)
	{
		ExpectLocks(Test, Game, When, NumLocks, NumLocks);
	}

	/** ForceClear logs a warning, which would fail the test. */
	void ExpectForceClear(FAutomationTestBase& Test)
	{
		Test.AddExpectedMessagePlain(TEXT("Force Clear Executed"), ELogVerbosity::Warning, EAutomationExpectedErrorFlags::Contains, 0);
	}

	void RunLocalTest(FAutomationTestBase& Test, void (*Body)(FAutomationTestBase&, const FInputLockGame&))
	{
		const FInputLockGame Game;
		if (!Game.IsReady() || Game.IsClient())
		{
			Test.AddError(TEXT("Needs a standalone or listen server game with InputLockTestGameMode. See the top of InputLockTests.cpp."));
			return;
		}
		ExpectForceClear(Test);
		Game.Reset();
		Body(Test, Game);
		Game.Reset();
		if (!Game.PC->GetPawn())
		{
			Game.PC->Respawn(/*bKeepPawn=*/false);
		}
	}
}

/** Defines a test that plays through within one frame. Its body has the parameters Test and Game. */
#define INPUT_LOCK_TEST(TestName) \
	static void TestName##Body(FAutomationTestBase& Test, const FInputLockGame& Game); \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInputLock##TestName##Test, "TransitionFX.InputLock.Local." #TestName, InputLockTestFlags) \
	bool FInputLock##TestName##Test::RunTest(const FString&) \
	{ \
		RunLocalTest(*this, &TestName##Body); \
		return true; \
	} \
	static void TestName##Body(FAutomationTestBase& Test, const FInputLockGame& Game)

// The block itself

INPUT_LOCK_TEST(BlocksUntilFadeInEnds)
{
	Game.FadeOut();
	ExpectLocks(Test, Game, TEXT("covered"), 1);
	Game.Start(ETransitionMode::Reverse);
	ExpectLocks(Test, Game, TEXT("fading in"), 1);
	Game.Finish();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 0);
}

INPUT_LOCK_TEST(KeepsLockFromBefore)
{
	Game.SetGameLock(true);
	Game.Start(ETransitionMode::Reverse);
	ExpectLocks(Test, Game, TEXT("fading in"), 2);
	Game.Finish();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
}

// The game gives control back early

INPUT_LOCK_TEST(EarlyRelease)
{
	Game.Start(ETransitionMode::Reverse);
	Game.Tick(3);
	Game.SetGameLock(false);
	Game.Tick(2);
	ExpectLocks(Test, Game, TEXT("released"), 0);
	Game.Finish();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 0);
}

INPUT_LOCK_TEST(EarlyReleaseThenLock)
{
	Game.Start(ETransitionMode::Reverse);
	Game.Tick(3);
	Game.SetGameLock(false);
	Game.Tick();
	Game.SetGameLock(true);
	Game.Finish();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
}

INPUT_LOCK_TEST(EarlyReleaseThenLockOfMoveOnly)
{
	Game.Start(ETransitionMode::Reverse);
	Game.Tick(3);
	Game.PC->SetIgnoreMoveInput(false);
	Game.Tick();
	Game.PC->SetIgnoreMoveInput(true);
	Game.Finish();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1, 0);
}

INPUT_LOCK_TEST(EarlyReleaseThenLockWhileCovered)
{
	Game.FadeOut();
	Game.SetGameLock(false);
	Game.Tick();
	Game.SetGameLock(true);
	Game.Start(ETransitionMode::Reverse);
	ExpectLocks(Test, Game, TEXT("fading in"), 2);
	Game.Finish();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
}

INPUT_LOCK_TEST(EarlyReleaseThenLockThenForceClear)
{
	Game.Start(ETransitionMode::Reverse);
	Game.Tick(2);
	Game.SetGameLock(false);
	Game.Tick();
	Game.SetGameLock(true);
	Game.TransitionFX->ForceClear();
	ExpectLocks(Test, Game, TEXT("after ForceClear"), 1);
}

// The player respawns while the screen is covered

INPUT_LOCK_TEST(Respawn)
{
	Game.FadeOut();
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned"), 1);
	Game.Tick(2);
	ExpectLocks(Test, Game, TEXT("two frames later"), 1);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 0);
}

INPUT_LOCK_TEST(RespawnWithLockInEventOnPossess)
{
	Game.FadeOut();
	AInputLockTestController::OnPossessed = &LockInput;
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned"), 2);
	Game.Tick(2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
}

INPUT_LOCK_TEST(RespawnWithLockInEventRestarted)
{
	Game.FadeOut();
	AInputLockTestPawn::OnRestarted = &LockInput;
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned"), 2);
	Game.Tick(2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
}

INPUT_LOCK_TEST(RespawnWithLockOfMoveOnly)
{
	Game.FadeOut();
	AInputLockTestPawn::OnRestarted = [](APlayerController& PC) { PC.SetIgnoreMoveInput(true); };
	Game.PC->Respawn(/*bKeepPawn=*/false);
	Game.Tick(2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1, 0);
}

INPUT_LOCK_TEST(RespawnWithSamePawn)
{
	Game.FadeOut();
	Game.PC->Respawn(/*bKeepPawn=*/true);
	Game.Tick();
	ExpectLocks(Test, Game, TEXT("respawned"), 1);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 0);
}

INPUT_LOCK_TEST(RespawnWithSamePawnAndLock)
{
	Game.FadeOut();
	AInputLockTestPawn::OnRestarted = &LockInput;
	Game.PC->Respawn(/*bKeepPawn=*/true);
	Game.Tick();
	ExpectLocks(Test, Game, TEXT("respawned"), 2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
}

/** The game assigns the pawn itself. Nothing resets the counters, so the block must not be added again. */
INPUT_LOCK_TEST(SetPawnWithoutPossess)
{
	APawn* OldPawn = Game.PC->GetPawn();
	APawn* OtherPawn = Game.World->SpawnActor<AInputLockTestPawn>();
	Game.FadeOut();
	Game.PC->SetPawn(OtherPawn);
	Game.Tick(2);
	ExpectLocks(Test, Game, TEXT("with the other pawn"), 1);
	Game.PC->SetPawn(OldPawn);
	Game.Tick(2);
	ExpectLocks(Test, Game, TEXT("with the old pawn"), 1);
	Game.PC->SetPawn(nullptr);
	Game.Tick(2);
	Game.PC->SetPawn(OldPawn);
	Game.Tick(2);
	ExpectLocks(Test, Game, TEXT("with the old pawn after none"), 1);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 0);
	OtherPawn->Destroy();
}

INPUT_LOCK_TEST(SetPawnAfterUnPossess)
{
	APawn* OldPawn = Game.PC->GetPawn();
	Game.FadeOut();
	Game.PC->UnPossess();
	Game.PC->SetPawn(OldPawn);
	Game.Tick(2);
	ExpectLocks(Test, Game, TEXT("with the old pawn"), 1);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 0);
	Game.PC->Possess(OldPawn);
}

INPUT_LOCK_TEST(PossessAfterUnPossessInSeparateFrames)
{
	APawn* OldPawn = Game.PC->GetPawn();
	Game.FadeOut();
	Game.PC->UnPossess();
	Game.Tick(3);
	ExpectLocks(Test, Game, TEXT("without a pawn"), 1);
	AInputLockTestController::OnPossessed = &LockInput;
	Game.PC->Possess(OldPawn);
	Game.Tick(2);
	ExpectLocks(Test, Game, TEXT("with the pawn again"), 2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
}

INPUT_LOCK_TEST(RespawnOfControllerThatKeepsLocks)
{
	Game.PC->bKeepLocksOnPossess = true;
	Game.FadeOut();
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned"), 1);
	AInputLockTestPawn::OnRestarted = &LockInput;
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned with a lock"), 2);
	Game.PC->Respawn(/*bKeepPawn=*/true);
	Game.Tick();
	ExpectLocks(Test, Game, TEXT("respawned with a second lock"), 3);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 2);
}

// The same with a cinematic: the engine then does not reset the counters

INPUT_LOCK_TEST(RespawnDuringCinematic)
{
	Game.SetCinematic(true);
	Game.FadeOut();
	ExpectLocks(Test, Game, TEXT("covered"), 2);
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned"), 2);
	Game.PC->Respawn(/*bKeepPawn=*/true);
	Game.Tick();
	ExpectLocks(Test, Game, TEXT("respawned with the same pawn"), 2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
	Game.SetCinematic(false);
	ExpectLocks(Test, Game, TEXT("after the cinematic"), 0);
}

INPUT_LOCK_TEST(RespawnStartsCinematic)
{
	Game.FadeOut();
	AInputLockTestPawn::OnRestarted = [](APlayerController& PC) { PC.SetCinematicMode(true, false, false, true, true); };
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned"), 2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
	Game.SetCinematic(false);
	ExpectLocks(Test, Game, TEXT("after the cinematic"), 0);
}

INPUT_LOCK_TEST(RespawnEndsCinematic)
{
	Game.SetCinematic(true);
	Game.FadeOut();
	AInputLockTestPawn::OnRestarted = [](APlayerController& PC) { PC.SetCinematicMode(false, false, false, true, true); };
	Game.PC->Respawn(/*bKeepPawn=*/false);
	ExpectLocks(Test, Game, TEXT("respawned"), 1);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 0);
}

INPUT_LOCK_TEST(CinematicStartsRightBeforeRespawn)
{
	Game.FadeOut();
	Game.SetCinematic(true);
	Game.PC->Respawn(/*bKeepPawn=*/false);
	Game.Tick(2);
	Game.FadeIn();
	ExpectLocks(Test, Game, TEXT("after the fade-in"), 1);
	Game.SetCinematic(false);
	ExpectLocks(Test, Game, TEXT("after the cinematic"), 0);
}

// Tests that take several frames

namespace
{
	/** Runs one step per frame. A step returns true when it is done; the test ends with the last one. */
	class FInputLockSteps : public IAutomationLatentCommand
	{
	public:
		using FStep = TFunction<bool(const FInputLockGame&)>;

		FInputLockSteps(FAutomationTestBase& InTest, TArray<FStep> InSteps)
			: Test(InTest), Steps(MoveTemp(InSteps)), EndTime(FPlatformTime::Seconds() + 90.0)
		{
		}

		virtual bool Update() override
		{
			if (FPlatformTime::Seconds() > EndTime)
			{
				Test.AddError(FString::Printf(TEXT("Timed out in step %d."), Index));
				return true;
			}
			// There is no player for some frames while a level loads or a client connects.
			const FInputLockGame Game;
			if (Game.IsReady() && Steps[Index](Game))
			{
				++Index;
			}
			return Index == Steps.Num();
		}

	private:
		FAutomationTestBase& Test;
		TArray<FStep> Steps;
		double EndTime;
		int32 Index = 0;
	};

	FInputLockSteps::FStep WaitFrames(int32 NumFrames)
	{
		return [NumFrames](const FInputLockGame&) mutable { return --NumFrames < 0; };
	}
}

/** Runs last (the tests are sorted by name), because it replaces the world. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInputLockLevelChangeTest, "TransitionFX.InputLock.Local.ZLevelChange", InputLockTestFlags)
bool FInputLockLevelChangeTest::RunTest(const FString&)
{
	const FInputLockGame StartGame;
	if (!StartGame.IsReady() || StartGame.IsClient())
	{
		AddError(TEXT("Needs a standalone or listen server game with InputLockTestGameMode. See the top of InputLockTests.cpp."));
		return true;
	}

	const FString Options = StartGame.World->GetNetMode() == NM_ListenServer ? TEXT("?listen") : TEXT("");
	const FName Level(TEXT("/Engine/Maps/Entry?game=/Script/TransitionFX_Dev.InputLockTestGameMode") + Options);
	const TWeakObjectPtr<UWorld> OldWorld = StartGame.World;
	StartGame.TransitionFX->OpenLevelWithTransition(StartGame.World, Level, StartGame.Preset, 1.0f);

	ADD_LATENT_AUTOMATION_COMMAND(FInputLockSteps(*this, {
		[OldWorld](const FInputLockGame& Game) { return Game.World != OldWorld.Get() && Game.TransitionFX->IsTransitionPlaying(); },
		[this](const FInputLockGame& Game)
		{
			ExpectLocks(*this, Game, TEXT("fading in in the new level"), 1);
			Game.SetGameLock(false);
			return true;
		},
		WaitFrames(2),
		[this](const FInputLockGame& Game)
		{
			TestTrue(TEXT("Still fading in"), Game.TransitionFX->IsTransitionPlaying());
			ExpectLocks(*this, Game, TEXT("released"), 0);
			Game.SetGameLock(true);
			return true;
		},
		[](const FInputLockGame& Game) { return !Game.TransitionFX->IsTransitionPlaying(); },
		WaitFrames(2),
		[this](const FInputLockGame& Game)
		{
			ExpectLocks(*this, Game, TEXT("after the fade-in"), 1);
			Game.SetGameLock(false);
			return true;
		},
	}));
	return true;
}

/** The server gives the client a new pawn while the client's screen is covered. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInputLockClientRespawnTest, "TransitionFX.InputLock.Client.Respawn", InputLockTestFlags)
bool FInputLockClientRespawnTest::RunTest(const FString&)
{
	ExpectForceClear(*this);
	const TSharedRef<TWeakObjectPtr<APawn>> OldPawn = MakeShared<TWeakObjectPtr<APawn>>();
	ADD_LATENT_AUTOMATION_COMMAND(FInputLockSteps(*this, {
		[](const FInputLockGame& Game) { return Game.IsClient(); },
		[](const FInputLockGame& Game)
		{
			Game.Reset();
			Game.Start(ETransitionMode::Forward);
			return true;
		},
		[](const FInputLockGame& Game) { return !Game.TransitionFX->IsTransitionPlaying(); },
		[this, OldPawn](const FInputLockGame& Game)
		{
			ExpectLocks(*this, Game, TEXT("covered"), 1);
			*OldPawn = Game.PC->GetPawn();
			Game.PC->ServerRespawn(/*bKeepPawn=*/false);
			return true;
		},
		[OldPawn](const FInputLockGame& Game) { return Game.PC->GetPawn() != OldPawn->Get(/*bEvenIfPendingKill=*/true); },
		WaitFrames(30),
		[this](const FInputLockGame& Game)
		{
			ExpectLocks(*this, Game, TEXT("respawned"), 1);
			Game.Start(ETransitionMode::Reverse);
			return true;
		},
		[](const FInputLockGame& Game) { return !Game.TransitionFX->IsTransitionPlaying(); },
		WaitFrames(2),
		[this](const FInputLockGame& Game)
		{
			ExpectLocks(*this, Game, TEXT("after the fade-in"), 0);
			return true;
		},
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInputLockClientEarlyReleaseTest, "TransitionFX.InputLock.Client.EarlyReleaseThenLock", InputLockTestFlags)
bool FInputLockClientEarlyReleaseTest::RunTest(const FString&)
{
	ExpectForceClear(*this);
	ADD_LATENT_AUTOMATION_COMMAND(FInputLockSteps(*this, {
		[](const FInputLockGame& Game) { return Game.IsClient(); },
		[](const FInputLockGame& Game)
		{
			Game.Reset();
			Game.Start(ETransitionMode::Reverse);
			return true;
		},
		WaitFrames(2),
		[this](const FInputLockGame& Game)
		{
			ExpectLocks(*this, Game, TEXT("fading in"), 1);
			Game.SetGameLock(false);
			return true;
		},
		WaitFrames(2),
		[this](const FInputLockGame& Game)
		{
			TestTrue(TEXT("Still fading in"), Game.TransitionFX->IsTransitionPlaying());
			ExpectLocks(*this, Game, TEXT("released"), 0);
			Game.SetGameLock(true);
			return true;
		},
		[](const FInputLockGame& Game) { return !Game.TransitionFX->IsTransitionPlaying(); },
		WaitFrames(2),
		[this](const FInputLockGame& Game)
		{
			ExpectLocks(*this, Game, TEXT("after the fade-in"), 1);
			Game.Reset();
			return true;
		},
	}));
	return true;
}

#undef INPUT_LOCK_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
