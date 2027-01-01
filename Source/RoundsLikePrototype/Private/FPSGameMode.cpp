// Copyright Jacob Jones 2026


#include "FPSGameMode.h"
#include "FPSPlayerState.h"
#include "FPSPlayerController.h"
#include "FPSCharacter.h"
#include "FPSHudController.h"
#include "FPSGameState.h"
#include "Subsystems/AbilityPoolSubsystem.h"
#include "Subsystems/SteamSessionSubsystem.h"
#include "Subsystems/MusicSubsystem.h"
#include "GameFramework/PlayerStart.h"

#include "EngineUtils.h"
#include "Enums/SpawnSide.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Spawns/FPSPlayerStart.h"

void AFPSGameMode::BeginPlay()
{
	Super::BeginPlay();

	FPSGameState = Cast<AFPSGameState>(GameState);

	UAbilitySystemGlobals::Get().InitGlobalData();
	bUseSeamlessTravel = true;
}

void AFPSGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (!IsValid(NewPlayer))
	{
		return;
	}

	if (!IsValid(FPSGameState))
	{
		FPSGameState = GetGameState<AFPSGameState>();
	}
	if (!IsValid(FPSGameState))
	{
		UE_LOG(LogTemp, Error, TEXT("MatchLog: PostLogin - Failed to retrieve FPSGameState."));
		return;
	}

	AFPSPlayerState* PS = NewPlayer->GetPlayerState<AFPSPlayerState>();
	UMatchInstanceSubsystem* MatchSubsystem = GetWorld()->GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

	if (PS == FPSGameState->PlayerOne || PS == FPSGameState->PlayerTwo)
	{
		return;
	}

	// Assign the player to an available slot.
	if (!IsValid(FPSGameState->PlayerOne))
	{
		FPSGameState->PlayerOne = PS;
	}
	else if (!IsValid(FPSGameState->PlayerTwo))
	{
		FPSGameState->PlayerTwo = PS;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("MatchLog: PostLogin - Match is already full."));
		return;
	}

	FPSGameState->UpdateMatchSubsystem();

	UE_LOG(LogTemp, Log, TEXT("MatchLog: Player joined. PlayerOne: %s | PlayerTwo: %s"), *GetNameSafe(FPSGameState->PlayerOne), *GetNameSafe(FPSGameState->PlayerTwo));
}

void AFPSGameMode::Logout(AController* Exiting)
{
	AFPSPlayerController* ExitingPlayer = Cast<AFPSPlayerController>(Exiting);
	AFPSPlayerState* ExitingPS = IsValid(Exiting) ? Exiting->GetPlayerState<AFPSPlayerState>() : nullptr;

	if (!IsValid(FPSGameState))
	{
		FPSGameState = GetGameState<AFPSGameState>();
	}

	// Determine whether this was one of the two match participants.
	const bool bWasPlayerOne = IsValid(FPSGameState) && FPSGameState->PlayerOne == ExitingPS;
	const bool bWasPlayerTwo = IsValid(FPSGameState) && FPSGameState->PlayerTwo == ExitingPS;

	// The remaining player wins by forfeit.
	AFPSPlayerState* RemainingPlayer = nullptr;

	if (bWasPlayerOne)
	{
		RemainingPlayer = FPSGameState->PlayerTwo;
	}
	else if (bWasPlayerTwo)
	{
		RemainingPlayer = FPSGameState->PlayerOne;
	}

	const bool bShouldEndMatch =
		HasAuthority() &&
		(bWasPlayerOne || bWasPlayerTwo) &&
		IsValid(RemainingPlayer) &&
		FPSGameState->MatchPhase != EMatchPhase::MatchEnd &&
		!bMatchEnding;

	Super::Logout(Exiting);

	if (IsValid(ExitingPlayer))
	{
		ReadyPlayers.Remove(ExitingPlayer);
	}

	if (bWasPlayerOne)
	{
		FPSGameState->PlayerOne = nullptr;
	}
	else if (bWasPlayerTwo)
	{
		FPSGameState->PlayerTwo = nullptr;
	}

	if (IsValid(FPSGameState))
	{
		FPSGameState->UpdateMatchSubsystem();
	}

	// End the match if a participant disconnected.
	if (bShouldEndMatch && IsValid(FPSGameState))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("MatchLog: Player [%s] disconnected. Remaining player [%s] wins by forfeit."),
			*GetNameSafe(ExitingPS),
			*GetNameSafe(RemainingPlayer));

		FPSGameState->MatchWinnerState = RemainingPlayer;

		SetMatchPhase(EMatchPhase::MatchEnd);
	}
}

void AFPSGameMode::InitGameState()
{
	Super::InitGameState();

	if (AFPSGameState* NewFPSGameState = GetGameState<AFPSGameState>())
	{
		NewFPSGameState->SetLoadingScreenState(EMatchLoadingScreenType::ArenaTravel, EMatchLoadingScreenPhase::Loading);
	}
}

#pragma region Arena Loading / Player Spawning

void AFPSGameMode::PrepareLoadNextArena()
{
	// Update PlayersSpawned count (Players will be destroyed across load.)
	SpawnedPlayers.Empty();

	// Determines which ESpawnSide each player will be spawning at in the next arena.
	bPlayerOneIsRed = FMath::RandBool();
	UsedPlayerStarts.Empty();

	ResetReadyPlayers();
	bHasStartedLoadingOutro = false;

	FPSGameState->SetLoadingScreenState(EMatchLoadingScreenType::ArenaTravel, EMatchLoadingScreenPhase::Intro);

	// LoadNextArena() is called once both player controllers have called NotifyLoadingAnimationFinished().
	
}

void AFPSGameMode::LoadNextArena()
{
	if (!ArenaMapData->GetRandomArenaMapPath(PendingArenaMapPath))
	{
		UE_LOG(LogTemp, Error, TEXT("LobbyLog: No valid arena maps found."));
		return;
	}

	FPSGameState->SetLoadingScreenState(EMatchLoadingScreenType::ArenaTravel, EMatchLoadingScreenPhase::Loading);

	GetWorld()->ServerTravel(PendingArenaMapPath);
}

void AFPSGameMode::HandleSeamlessTravelPlayer(AController*& C)
{
	Super::HandleSeamlessTravelPlayer(C);

	RebindPlayerStates();
}

void AFPSGameMode::PostSeamlessTravel()
{
	Super::PostSeamlessTravel();

	FPSGameState = GetGameState<AFPSGameState>();

	if (!IsValid(FPSGameState))
	{
		UE_LOG(LogTemp, Error, TEXT("MatchLog: Failed to retrieve GameState after seamless travel."));
		return;
	}
	
	FPSGameState->InitializeMatchData();

	RebindPlayerStates();

	FPSGameState->UpdateMatchSubsystem();

	UE_LOG(LogTemp, Log,
		TEXT("MatchLog: FPSGameMode::PostSeamlessTravel() - PlayerOne: [%s] PlayerTwo: [%s]"),
		*GetNameSafe(FPSGameState->PlayerOne),
		*GetNameSafe(FPSGameState->PlayerTwo));

	bHasFinishedTravel = true;

	TryRoundStart();
}

void AFPSGameMode::RebindPlayerStates()
{
	if (!IsValid(FPSGameState))
	{
		FPSGameState = GetGameState<AFPSGameState>();
	}

	if (!IsValid(FPSGameState))
	{
		return;
	}

	UMatchInstanceSubsystem* MatchSubsystem = GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

	if (!MatchSubsystem)
	{
		return;
	}

	const int32 PlayerOneId = MatchSubsystem->MatchData.PlayerOneId;
	const int32 PlayerTwoId = MatchSubsystem->MatchData.PlayerTwoId;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();

		if (!IsValid(PC))
		{
			continue;
		}

		AFPSPlayerState* PS = PC->GetPlayerState<AFPSPlayerState>();

		if (!IsValid(PS))
		{
			continue;
		}

		if (PS->GetPlayerId() == PlayerOneId)
		{
			FPSGameState->PlayerOne = PS;
		}
		else if (PS->GetPlayerId() == PlayerTwoId)
		{
			FPSGameState->PlayerTwo = PS;
		}
	}

	UE_LOG(LogTemp, Log,
		TEXT("MatchLog: Rebound PlayerStates. PlayerOne: %s | PlayerTwo: %s"),
		*GetNameSafe(FPSGameState->PlayerOne),
		*GetNameSafe(FPSGameState->PlayerTwo));
}

void AFPSGameMode::RestartPlayer(AController* NewPlayer)
{
	AActor* StartSpot = ChoosePlayerStart(NewPlayer);

	RestartPlayerAtPlayerStart(NewPlayer, StartSpot);

	// Attempt to start the round.
	SpawnedPlayers.Add(NewPlayer);
	TryRoundStart();
}

ESpawnSide AFPSGameMode::GetSpawnSide(AController* Player)
{
	AFPSPlayerState* PS = Player->GetPlayerState<AFPSPlayerState>();

	if (!IsValid(FPSGameState))
	{
		FPSGameState = GetGameState<AFPSGameState>();
		FPSGameState->InitializeMatchData(); // This actually syncronizes data with subsystem. Function name isn't great.
	}

	if (!FPSGameState)
	{
		return bPlayerOneIsRed ? ESpawnSide::Red : ESpawnSide::Blue;
	}

	if (PS == FPSGameState->PlayerOne)
	{
		return bPlayerOneIsRed ? ESpawnSide::Red : ESpawnSide::Blue;
	}

	return bPlayerOneIsRed ? ESpawnSide::Blue : ESpawnSide::Red;
}

AActor* AFPSGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	/* Note:
	 *		 Blue and Red are just codenames for this code for preventing players from spawning at player starts near each other.
	 *		 Goal is just to provide a bit of variety to the spawn locations without making anything biased towards a certain player.
	 */

	// Determine which player has "Red" spawns and which player has "Blue" spawns.
	ESpawnSide DesiredSide = GetSpawnSide(Player);
	TArray<AFPSPlayerStart*> AvailableStarts;

	for (AFPSPlayerStart* Start : TActorRange<AFPSPlayerStart>(GetWorld()))
	{
		if (Start->SpawnSide == DesiredSide)
		{
			if (!UsedPlayerStarts.Contains(Start))
			{
				AvailableStarts.Add(Start);
			}
		}
	}

	if (AvailableStarts.Num() > 0)
	{
		AFPSPlayerStart* ChosenStart = AvailableStarts[FMath::RandRange(0, AvailableStarts.Num() - 1)];
		UsedPlayerStarts.Add(ChosenStart);
		return ChosenStart;
	}

	return Super::ChoosePlayerStart_Implementation(Player);
}

#pragma endregion

void AFPSGameMode::SetMatchPhase(EMatchPhase NewPhase)
{
	FString PhaseString = UEnum::GetValueAsString(NewPhase);
	//GEngine->AddOnScreenDebugMessage(-1, 5.0f, FColor::Cyan, FString::Printf(TEXT("Set Match Phase To: [%s]"), *PhaseString));

	UE_LOG(LogTemp, Warning,
		TEXT("SetMatchPhase: %s Authority=%d"),
		*UEnum::GetValueAsString(NewPhase),
		HasAuthority());

	if (!FPSGameState)
	{
		UE_LOG(LogTemp, Error, TEXT("FPSGameState is NULL. Please assign a GameState derived from FPSGameState in the GameMode class details panel."));
		return;
	}

	FPSGameState->MatchPhase = NewPhase;
	FPSGameState->HandleMatchPhaseChanged();

	FPSGameState->UpdateMatchSubsystem();

	switch (NewPhase)
	{
		case EMatchPhase::AbilityDraft:
			/* == MATCH REPLICATION NOTE ==
			* Player controllers react locally to this change, and setup their own UI based on FPSGameState->CurrentLoserState.
			* Only losers can select the ability, the winners just get to watch.
			*/
			break;

		case EMatchPhase::RoundStarting:
			/* == MATCH REPLICATION NOTE ==
			 * The ability draft phase has finished. Begin preparing the next round. 
			 * AFPSGameMode::TryRoundStart() is called only after map is loaded and both players have spawned in.
			 */

			if (FPSGameState)
			{
				FPSGameState->StartKillSlowdown();
			}
			
			PrepareLoadNextArena();
			break;

		case EMatchPhase::InRound:
			SetPlayersControlEnabled(true);
			break;

		case EMatchPhase::RoundEnd:
			/* == MATCH REPLICATION NOTE ==
			 * Player controllers react locally to this change, and begin their animations, ui, etc. for round ending.
			 * Once completed, it calls AFPSGameMode::ServerNotifyRoundEndComplete().
			 * Only once all players have reported complete, will AFPSGameMode::SetMatchPhase(EMatchPhase::AbilityDraft) be called.
			 */
			break;

		case EMatchPhase::MatchEnd:
			EndMatch();
			break;

		default:
			break;
	}
}

#pragma region Round Starting
void AFPSGameMode::TryRoundStart()
{
	UE_LOG(LogTemp, Log, TEXT("TransitionLog: TryRoundStart() called."));

	if (!IsValid(FPSGameState))
	{
		UE_LOG(LogTemp, Log, TEXT("TransitionLog: FPSGameState invalid. Attempting to retrieve it."));
		FPSGameState = GetGameState<AFPSGameState>();
	}

	if (!IsValid(FPSGameState))
	{
		UE_LOG(LogTemp, Error, TEXT("TransitionLog: TryRoundStart aborted. FPSGameState is still invalid."));
		return;
	}

	const bool bCorrectMatchPhase = FPSGameState->MatchPhase == EMatchPhase::RoundStarting;
	const bool bTravelFinished = bHasFinishedTravel;
	const bool bBothPlayersSpawned = SpawnedPlayers.Num() >= 2;

	UE_LOG(LogTemp, Warning,
		TEXT("TransitionLog: TryRoundStart conditions. MatchPhase=%s (Correct=%d) | bHasFinishedTravel=%d | SpawnedPlayers=%d (Enough=%d) | bHasStartedLoadingOutro=%d"),
		*UEnum::GetValueAsString(FPSGameState->MatchPhase),
		bCorrectMatchPhase,
		bTravelFinished,
		SpawnedPlayers.Num(),
		bBothPlayersSpawned,
		bHasStartedLoadingOutro);

	if (FPSGameState->MatchPhase == EMatchPhase::RoundStarting && bHasFinishedTravel && (SpawnedPlayers.Num() >= 2))
	{
		// TO DO: Do not start round countdown until outro animation has completed.
		UE_LOG(LogTemp, Warning, TEXT("TransitionLog: All TryRoundStart conditions passed. Starting outro."));

		if (!bHasStartedLoadingOutro)
		{
			UWorld* World = GetWorld();
			if (!IsValid(World))
			{
				UE_LOG(LogTemp, Warning, TEXT("MatchLog: UpdateMatchSubsystem aborted. World is invalid."));
				return;
			}

			UGameInstance* GameInstance = World->GetGameInstance();
			if (!IsValid(GameInstance))
			{
				UE_LOG(LogTemp, Warning, TEXT("MatchLog: UpdateMatchSubsystem aborted. GameInstance is invalid."));
				return;
			}

			UMatchInstanceSubsystem* MatchSubsystem = GameInstance->GetSubsystem<UMatchInstanceSubsystem>();
			if (!IsValid(MatchSubsystem))
			{
				UE_LOG(LogTemp, Warning, TEXT("MatchLog: UpdateMatchSubsystem aborted. MatchSubsystem is invalid."));
				return;
			}

			bHasStartedLoadingOutro = true;
			ResetReadyPlayers();
			FPSGameState->SetLoadingScreenState(MatchSubsystem->bIsFirstArenaLoad ? EMatchLoadingScreenType::ReturningToMenu : EMatchLoadingScreenType::ArenaTravel, EMatchLoadingScreenPhase::Outro);
			MatchSubsystem->bIsFirstArenaLoad = false;
			UE_LOG(LogTemp, Log, TEXT("TransitionLog: AFPSGameMode has started loading the outro."));
			return;
		}
	}
}

void AFPSGameMode::BeginRoundStartCountdown()
{
	/** This timer acts as a countdown */

	// Ready?
	// (1s)
	// Fight!

	GetWorldTimerManager().SetTimer(
		MatchTimerHandle,
		this,
		&AFPSGameMode::StartRound,
		2.0f,
		false
	);
}

void AFPSGameMode::StartRound()
{
	// Players should already be spawned by this point. Countdown has ended. Fight!
	SetMatchPhase(EMatchPhase::InRound);
	FPSGameState->RoundNumber++;
}
#pragma endregion

void AFPSGameMode::OnPlayerDefeated(APlayerController* Loser)
{
	if (FPSGameState->MatchPhase != EMatchPhase::InRound)
	{
		return;
	}

	AFPSPlayerState* LosingPlayer = Loser->GetPlayerState<AFPSPlayerState>();
	// Assign loser.
	FPSGameState->CurrentLoserState = LosingPlayer;

	#pragma region Create Snapshot of PlayerName and send to the MatchInstanceSubsystem.
	UMatchInstanceSubsystem* MatchSubsystem = GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

	if (MatchSubsystem)
	{
		FMatchData CopyData = MatchSubsystem->GetMatchData();
		if (FPSGameState->CurrentLoserState == FPSGameState->PlayerOne)
		{
			CopyData.PlayerOneName = FPSGameState->CurrentLoserState->GetPlayerName();
		}
		else if (FPSGameState->CurrentLoserState == FPSGameState->PlayerTwo)
		{
			CopyData.PlayerTwoName = FPSGameState->CurrentLoserState->GetPlayerName();
		}
		MatchSubsystem->SetMatchData(CopyData);
	}
	#pragma endregion

	UE_LOG(LogTemp, Log, TEXT("MatchLog: LosingPlayer: %s | PlayerOne: %s | PlayerTwo: %s"), *GetNameSafe(LosingPlayer), *GetNameSafe(FPSGameState->PlayerOne), *GetNameSafe(FPSGameState->PlayerTwo));

	if (!IsValid(LosingPlayer) ||
		!IsValid(FPSGameState->PlayerOne) ||
		!IsValid(FPSGameState->PlayerTwo))
	{
		UE_LOG(LogTemp, Error, TEXT("MatchLog: Cannot award round win. PlayerState references are invalid."));
		return;
	}

	FPSGameState->StartKillSlowdown();

	#pragma region Check Current Round Best of 3 Series
	UE_LOG(LogTemp, Log, TEXT("MatchLog: FPSGameMode::OnPlayerDefeated() BEFORE Assigning RoundWins: PlayerOneRoundWins: [%d] | PlayerTwoRoundWins: [%d]"), FPSGameState->PlayerOneRoundWins, FPSGameState->PlayerTwoRoundWins);

	// First, check if round ends (if best out of 2 has completed)
	if (LosingPlayer == FPSGameState->PlayerOne)
	{
		UE_LOG(LogTemp, Log, TEXT("MatchLog: FPSGameMode::OnPlayerDefeated() PlayerOne lost, so PlayerTwoRoundWins is incremented by 1."));
		FPSGameState->PlayerTwoRoundWins++;
	}
	else if (LosingPlayer == FPSGameState->PlayerTwo)
	{
		UE_LOG(LogTemp, Log, TEXT("MatchLog: FPSGameMode::OnPlayerDefeated() PlayerTwo lost, so PlayerOneRoundWins is incremented by 1."));
		FPSGameState->PlayerOneRoundWins++;
	}

	UE_LOG(LogTemp, Log, TEXT("MatchLog: FPSGameMode::OnPlayerDefeated() AFTER Assigning RoundWins: PlayerOneRoundWins: [%d] | PlayerTwoRoundWins: [%d]"), FPSGameState->PlayerOneRoundWins, FPSGameState->PlayerTwoRoundWins);
	
	// If the round series is not yet over, immediately call RoundEnd without assigning points or current loser on GameState.
	if (FPSGameState->PlayerOneRoundWins < RoundSeriesWinsNeeded && FPSGameState->PlayerTwoRoundWins < RoundSeriesWinsNeeded)
	{
		SetMatchPhase(EMatchPhase::RoundEnd);
		return;
	}
	#pragma endregion

	#pragma region Round Over, Assign Loser and Award Points to Winner

	bool bMatchEnd = false;

	// Award points and determine if match is over.
	if (FPSGameState->CurrentLoserState == FPSGameState->PlayerOne)
	{
		GivePoint(2);

		if (FPSGameState->PlayerTwoWins >= WinsRequired)
		{
			bMatchEnd = true;
			FPSGameState->RoundWinHistory.Empty();
			FPSGameState->MatchWinnerState = FPSGameState->PlayerTwo;
		}
	}
	else if (FPSGameState->CurrentLoserState == FPSGameState->PlayerTwo)
	{
		GivePoint(1);

		if (FPSGameState->PlayerOneWins >= WinsRequired)
		{
			bMatchEnd = true;
			FPSGameState->RoundWinHistory.Empty();
			FPSGameState->MatchWinnerState = FPSGameState->PlayerOne;
		}
	}

	if (bMatchEnd)
	{
		SetMatchPhase(EMatchPhase::MatchEnd);
	}
	else
	{

		SetMatchPhase(EMatchPhase::RoundEnd);
	}
	#pragma endregion
}

#pragma region Draft Phase
void AFPSGameMode::StartDraft()
{
	UE_LOG(LogTemp, Warning,
		TEXT("DraftLog: StartDraft() ENTERED. Authority=%d Started=%d Waiting=%d"),
		HasAuthority(),
		bHasStartedDraft,
		bWaitingForAbilityDefinitions);

	if (!HasAuthority() || bHasStartedDraft || bWaitingForAbilityDefinitions)
	{
		UE_LOG(LogTemp, Warning, TEXT("DraftLog: StartDraft() rejected by initial conditions."));
		return;
	}

	UAbilityPoolSubsystem* AbilityPool = GetGameInstance()->GetSubsystem<UAbilityPoolSubsystem>();

	if (!IsValid(AbilityPool))
	{
		UE_LOG(LogTemp, Error, TEXT("DraftLog: AbilityPoolSubsystem is invalid."));
		return;
	}

	const bool bDefinitionsLoaded = AbilityPool->AreAbilityDefinitionsLoaded();

	UE_LOG(LogTemp, Warning,
		TEXT("DraftLog: AbilityPool retrieved. AreAbilityDefinitionsLoaded=%d"),
		bDefinitionsLoaded);

	if (!bDefinitionsLoaded)
	{
		UE_LOG(LogTemp, Warning, TEXT("DraftLog: Binding to OnAbilityDefinitionsReady."));

		bWaitingForAbilityDefinitions = true;

		AbilityPool->OnAbilityDefinitionsReady.AddUObject(
			this,
			&AFPSGameMode::HandleAbilityDefinitionsReady
		);

		if (AbilityPool->AreAbilityDefinitionsLoaded())
		{
			UE_LOG(LogTemp, Warning, TEXT("DraftLog: Definitions became ready during binding."));
			HandleAbilityDefinitionsReady();
		}

		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("DraftLog: Definitions already marked loaded. Beginning draft immediately."));

	BeginDraftNow();
}

void AFPSGameMode::HandleAbilityDefinitionsReady()
{
	if (!HasAuthority() || !bWaitingForAbilityDefinitions)
	{
		return;
	}

	UAbilityPoolSubsystem* AbilityPool = GetGameInstance()->GetSubsystem<UAbilityPoolSubsystem>();

	if (IsValid(AbilityPool))
	{
		AbilityPool->OnAbilityDefinitionsReady.RemoveAll(this);
	}

	bWaitingForAbilityDefinitions = false;

	UE_LOG(LogTemp, Warning, TEXT("DraftLog: AbilityDefinitions ready. Continuing draft."));

	BeginDraftNow();
}

void AFPSGameMode::BeginDraftNow()
{
	UE_LOG(LogTemp, Warning, TEXT("DraftLog: BeginDraftNow() ENTERED. Started=%d"), bHasStartedDraft);

	if (!HasAuthority() || bHasStartedDraft)
	{
		return;
	}

	// Initialize Draft Phase
	bHasStartedDraft = true;
	FPSGameState->ResetPlayerRoundWins();
	FPSGameState->EconomyComponent->InitializeBottlecapAllocations();
	GenerateAbilityChoices();

	// Start Draft Timer
	FPSGameState->DraftDuration = DraftTimeLimit;
	FPSGameState->DraftEndServerTime = FPSGameState->GetServerWorldTimeSeconds() + DraftTimeLimit;
	GetWorldTimerManager().SetTimer(MatchTimerHandle, this, &AFPSGameMode::HandleDraftTimeExpired, DraftTimeLimit, false);

	// Enter Draft Phase
	SetMatchPhase(EMatchPhase::AbilityDraft);
	SetPlayersControlEnabled(false);
}

void AFPSGameMode::HandleDraftTimeExpired()
{
	// Apply whatever abilities are currently selected.
	Cast<AFPSPlayerController>(FPSGameState->CurrentLoserState->GetPlayerController())->Client_ForceDraftEnd(true);
	FinishDraft();
}

void AFPSGameMode::PlayerFinishedDraft(AFPSPlayerController* PC)
{
	if (FPSGameState->MatchPhase == EMatchPhase::AbilityDraft)
	{
		if (PC->GetPlayerState<AFPSPlayerState>() == FPSGameState->CurrentLoserState)
		{
			FinishDraft();
		}
	}
}

void AFPSGameMode::FinishDraft()
{
	if (FPSGameState->MatchPhase != EMatchPhase::AbilityDraft)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(MatchTimerHandle);

	FPSGameState->PlayerOneRoundWins = 0;
	FPSGameState->PlayerTwoRoundWins = 0;

	SetMatchPhase(EMatchPhase::RoundStarting);
	bHasStartedDraft = false;
}
#pragma endregion

#pragma region Match Ending
void AFPSGameMode::EndMatch()
{
	if (!HasAuthority() || bMatchEnding) { return; }

	bMatchEnding = true;

	if (IsValid(FPSGameState) && IsValid(FPSGameState->MatchWinnerState))
	{
		UE_LOG(LogTemp, Log, TEXT("Match has ended! Winner is [%s]"), *GetNameSafe(FPSGameState->MatchWinnerState));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Match has ended, but no valid winner was found."));
	}

	UMatchInstanceSubsystem* MatchSubsystem = GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

	if (!IsValid(MatchSubsystem))
	{
		UE_LOG(LogTemp, Error, TEXT("MatchLog: EndMatch failed to retrieve MatchInstanceSubsystem."));
		return;
	}

	GetWorldTimerManager().ClearTimer(MatchTimerHandle);

	switch (MatchSubsystem->GetMatchSessionType())
	{
	case EMatchSessionType::Hosted:
		ReturnToLobby();
		break;

	case EMatchSessionType::Matchmaking:
		ReturnToMainMenu();
		break;

	default:
		UE_LOG(LogTemp, Error, TEXT("MatchLog: EndMatch encountered an invalid session type."));
		break;
	}
}

void AFPSGameMode::ReturnToLobby()
{
	if (UMusicSubsystem* MusicSubsystem = GetGameInstance()->GetSubsystem<UMusicSubsystem>())
	{
		MusicSubsystem->StopMusic(0.0f);
	}

	if (!HasAuthority()) { return; }

	UE_LOG(LogTemp, Log, TEXT("MatchLog: Returning to lobby."));

	GetWorld()->ServerTravel(TEXT("/Game/Maps/Menus/L_Lobby"));
}

void AFPSGameMode::ReturnToMainMenu()
{
	if (UMusicSubsystem* MusicSubsystem = GetGameInstance()->GetSubsystem<UMusicSubsystem>())
	{
		MusicSubsystem->StopMusic(0.0f);
	}

	if (!HasAuthority()) { return; }

	USteamSessionSubsystem* SteamSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

	if (!IsValid(SteamSubsystem))
	{
		UE_LOG(LogTemp, Error, TEXT("MatchLog: Failed to retrieve SteamSessionSubsystem."));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("MatchLog: Requesting Steam session destruction."));

	SteamSubsystem->OnDestroySessionComplete.AddUniqueDynamic(
		this,
		&AFPSGameMode::HandleSessionDestroyed
	);

	SteamSubsystem->DestroySession();
}

void AFPSGameMode::HandleSessionDestroyed(bool bWasSuccessful)
{
	USteamSessionSubsystem* SteamSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

	if (IsValid(SteamSubsystem))
	{
		SteamSubsystem->OnDestroySessionComplete.RemoveDynamic(
			this,
			&AFPSGameMode::HandleSessionDestroyed
		);
	}

	if (!bWasSuccessful)
	{
		UE_LOG(LogTemp, Error, TEXT("MatchLog: Failed to destroy Steam session."));

		return;
	}

	UE_LOG(LogTemp, Log, TEXT("MatchLog: Steam session successfully destroyed."));

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AFPSPlayerController* PC = Cast<AFPSPlayerController>(It->Get());

		if (IsValid(PC))
		{
			PC->ClientReturnToMainMenu();
		}
	}
}
#pragma endregion

#pragma region Server Pending Players Ready
void AFPSGameMode::NotifyRoundEndComplete(AFPSPlayerController* PlayerController)
{
	if (ReadyPlayers.Contains(PlayerController))
	{
		return;
	}

	ReadyPlayers.Add(PlayerController);

	/** Advance to AbilityDraft phase once all players are ready. */
	if (ReadyPlayers.Num() == 2)
	{
		ResetReadyPlayers();

		const bool bSeriesComplete = FPSGameState->PlayerOneRoundWins >= RoundSeriesWinsNeeded || FPSGameState->PlayerTwoRoundWins >= RoundSeriesWinsNeeded;

		if (bSeriesComplete)
		{
			PresentMatchState(true);
		}
		else
		{
			PresentMatchState(false);
			FPSGameState->RoundWinHistory.Add((FPSGameState->CurrentLoserState == FPSGameState->PlayerOne) ? 1 : 0);
		}
		
	}
}

void AFPSGameMode::NotifyMatchStateDisplayComplete(AFPSPlayerController* PlayerController)
{
	if (ReadyPlayers.Contains(PlayerController))
	{
		return;
	}

	ReadyPlayers.Add(PlayerController);

	/** Advance to AbilityDraft phase once all players are ready. */
	if (ReadyPlayers.Num() == 2)
	{
		ResetReadyPlayers();

		const bool bSeriesComplete = FPSGameState->PlayerOneRoundWins >= RoundSeriesWinsNeeded || FPSGameState->PlayerTwoRoundWins >= RoundSeriesWinsNeeded;

		if (bSeriesComplete)
		{
			StartDraft();
		}
		else
		{
			SetMatchPhase(EMatchPhase::RoundStarting);
		}
	}
}

void AFPSGameMode::NotifyLoadingAnimationFinished(AFPSPlayerController* PlayerController, EMatchLoadingScreenPhase FinishedPhase)
{
	UE_LOG(LogTemp, Warning, TEXT("TransitionLog: NotifyLoadingAnimationFinished called. PlayerController=%s FinishedPhase=%s"),
		*GetNameSafe(PlayerController),
		*UEnum::GetValueAsString(FinishedPhase));

	if (!IsValid(PlayerController) || !IsValid(FPSGameState))
	{
		UE_LOG(LogTemp, Error, TEXT("TransitionLog: Invalid PlayerController or FPSGameState. PCValid=%d GameStateValid=%d"),
			IsValid(PlayerController),
			IsValid(FPSGameState));
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("TransitionLog: Current state. LoadingType=%s LoadingPhase=%s MatchPhase=%s ReadyPlayers=%d SpawnedPlayers=%d bHasFinishedTravel=%d bHasStartedLoadingOutro=%d"),
		*UEnum::GetValueAsString(FPSGameState->LoadingScreenType),
		*UEnum::GetValueAsString(FPSGameState->LoadingScreenPhase),
		*UEnum::GetValueAsString(FPSGameState->MatchPhase),
		ReadyPlayers.Num(),
		SpawnedPlayers.Num(),
		bHasFinishedTravel,
		bHasStartedLoadingOutro);

	// Ignore acknowledgements for an outdated or unexpected phase.
	if (FinishedPhase != FPSGameState->LoadingScreenPhase)
	{
		UE_LOG(LogTemp, Warning, TEXT("TransitionLog: Rejecting acknowledgement. Received phase=%s, expected phase=%s"),
			*UEnum::GetValueAsString(FinishedPhase),
			*UEnum::GetValueAsString(FPSGameState->LoadingScreenPhase));
		return;
	}

	if (ReadyPlayers.Contains(PlayerController))
	{
		UE_LOG(LogTemp, Warning, TEXT("TransitionLog: Ignoring duplicate acknowledgement from %s."),
			*GetNameSafe(PlayerController));
		return;
	}

	ReadyPlayers.Add(PlayerController);

	UE_LOG(LogTemp, Warning, TEXT("TransitionLog: Player acknowledged animation. Player=%s ReadyPlayers=%d/2"),
		*GetNameSafe(PlayerController),
		ReadyPlayers.Num());

	// Advance once all players are ready.
	if (ReadyPlayers.Num() == 2)
	{
		UE_LOG(LogTemp, Warning, TEXT("TransitionLog: Both players acknowledged. FinishedPhase=%s"),
			*UEnum::GetValueAsString(FinishedPhase));

		if (FinishedPhase == EMatchLoadingScreenPhase::Intro)
		{
			// When intro is finished playing, begin the synchronous load for next arena.
			ResetReadyPlayers();
			LoadNextArena();
		}
		else if (FinishedPhase == EMatchLoadingScreenPhase::Outro)
		{
			// When outro is finished playing, begin the round start countdown.
			ResetReadyPlayers();

			bHasFinishedTravel = false;

			FPSGameState->SetLoadingScreenState(EMatchLoadingScreenType::None, EMatchLoadingScreenPhase::None);
			BeginRoundStartCountdown();
		}
	}
}
#pragma endregion

#pragma region Presentation

void AFPSGameMode::PresentMatchState(bool IsFullPoint)
{
	// Player controllers need to react and then display the state themselves locally.
	FPSGameState->HandlePresentMatchState(IsFullPoint);
}

#pragma endregion

#pragma region Utility

void AFPSGameMode::ResetReadyPlayers()
{
	ReadyPlayers.Empty();
}

void AFPSGameMode::GivePoint(uint8 PlayerID)
{

	if (PlayerID == 1)
	{
		FPSGameState->PlayerOneWins++;
	}
	else
	{
		FPSGameState->PlayerTwoWins++;
	}
}

void AFPSGameMode::GenerateAbilityChoices()
{
	if (!HasAuthority()) { return; }

	UAbilityPoolSubsystem* AbilityPool = GetGameInstance()->GetSubsystem<UAbilityPoolSubsystem>();

	if (!AbilityPool) { return; }

	FAbilityPoolContext Context;

	Context.OwnedAbilities = FPSGameState->CurrentLoserState->GetOwnedAbilityTags();
	Context.OfferCount = 5;

	for (const FGameplayTag& AbilityTag : FPSGameState->CurrentLoserState->AccruedAbilities)
	{
		Context.OwnedAbilities.AddTag(AbilityTag);
	}

	FPSGameState->EconomyComponent->CurrentAbilityOffers = AbilityPool->GetAbilityOffers(Context);

	UE_LOG(LogTemp, Warning, TEXT("Generated %d ability offers on SERVER"), FPSGameState->EconomyComponent->CurrentAbilityOffers.Num());

	for (const FPrimaryAssetId& ID : FPSGameState->EconomyComponent->CurrentAbilityOffers)
	{
		UE_LOG(LogTemp, Warning, TEXT("  Offer: %s"), *ID.ToString());
	}
}

void AFPSGameMode::DestroyPawns()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();

		if (IsValid(PC) && IsValid(PC->GetPawn()))
		{
			PC->GetPawn()->Destroy();
		}
	}
}

void AFPSGameMode::SetPlayersControlEnabled(bool bEnabled)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AFPSPlayerController* PC = Cast<AFPSPlayerController>(It->Get()))
		{
			if (AFPSCharacter* Character = Cast<AFPSCharacter>(PC->GetPawn()))
			{
				Character->SetCanControl(bEnabled);
			}
		}
	}
}
#pragma endregion
