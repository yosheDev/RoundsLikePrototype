// Copyright Jacob Jones 2026


#include "LobbyGameMode.h"

#include "FPSGameState.h"
#include "FPSPlayerState.h"
#include "Subsystems/MatchInstanceSubsystem.h"
#include "Subsystems/SteamSessionSubsystem.h"
#include "Data/ArenaMaps.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LobbyPlayerController.h"
#include "Engine/GameInstance.h"

AFPSLobbyGameMode::AFPSLobbyGameMode()
{
    GameStateClass = AFPSGameState::StaticClass();
    PlayerStateClass = AFPSPlayerState::StaticClass();

    // Preserve PlayerControllers and PlayerStates when travelling to the arena.
    bUseSeamlessTravel = true;
}

void AFPSLobbyGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (!HasAuthority())
    {
        return;
    }

    FPSGameState = GetGameState<AFPSGameState>();

    if (!IsValid(FPSGameState))
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: AFPSLobbyGameMode could not find AFPSGameState."));
        return;
    }

    UMatchInstanceSubsystem* MatchSubsystem = GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

    if (!IsValid(MatchSubsystem))
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: Could not find MatchInstanceSubsystem."));
        return;
    }

    // Start this lobby with fresh match data.
    MatchSubsystem->InitializeMatchData();

    FPSGameState->PlayerOne = nullptr;
    FPSGameState->PlayerTwo = nullptr;
    FPSGameState->MatchPhase = EMatchPhase::WaitingForPlayers;

    FPSGameState->UpdateMatchSubsystem();

    UE_LOG(LogTemp, Log, TEXT("LobbyLog: Lobby initialized. Waiting for players."));

    APlayerController* LocalController = GetWorld()->GetFirstPlayerController();

    if (IsValid(LocalController))
    {
        AFPSPlayerState* LocalPlayerState = LocalController->GetPlayerState<AFPSPlayerState>();

        if (IsValid(LocalPlayerState))
        {
            RegisterPlayer(LocalPlayerState);
        }
    }
}

void AFPSLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    if (!HasAuthority())
    {
        return;
    }

    AFPSPlayerState* PlayerState = NewPlayer
        ? NewPlayer->GetPlayerState<AFPSPlayerState>()
        : nullptr;

    if (!IsValid(PlayerState))
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: Joined player has an invalid FPSPlayerState."));
        return;
    }

    RegisterPlayer(PlayerState);
}

void AFPSLobbyGameMode::Logout(AController* Exiting)
{
    if (HasAuthority())
    {
        AFPSPlayerState* PlayerState = Exiting
            ? Exiting->GetPlayerState<AFPSPlayerState>()
            : nullptr;

        if (IsValid(PlayerState))
        {
            UnregisterPlayer(PlayerState);
        }
    }

    Super::Logout(Exiting);
}

void AFPSLobbyGameMode::RegisterPlayer(AFPSPlayerState* PlayerState)
{
    if (!IsValid(PlayerState) || !IsValid(FPSGameState))
    {
        return;
    }

    UMatchInstanceSubsystem* MatchSubsystem = GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

    if (!IsValid(MatchSubsystem))
    {
        return;
    }

    FMatchData& MatchData = MatchSubsystem->MatchData;

    const int32 PlayerId = PlayerState->GetPlayerId();

    if (PlayerId == INDEX_NONE)
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: Player has an invalid PlayerId."));
        return;
    }

    // Avoid registering the same player twice.
    if (MatchData.PlayerOneId == PlayerId || MatchData.PlayerTwoId == PlayerId)
    {
        UE_LOG(LogTemp, Warning, TEXT("LobbyLog: Player %d is already registered."), PlayerId);
        return;
    }

    if (MatchData.PlayerOneId == INDEX_NONE)
    {
        MatchData.PlayerOneId = PlayerId;
        MatchData.PlayerOne = PlayerState;
        MatchData.PlayerOneName = PlayerState->PlayerDisplayName;
        FPSGameState->PlayerOne = PlayerState;

        UE_LOG(LogTemp, Log, TEXT("LobbyLog: Registered Player One. ID=%d"), PlayerId);
    }
    else if (MatchData.PlayerTwoId == INDEX_NONE)
    {
        MatchData.PlayerTwoId = PlayerId;
        MatchData.PlayerTwo = PlayerState;
        MatchData.PlayerTwoName = PlayerState->PlayerDisplayName;
        FPSGameState->PlayerTwo = PlayerState;

        UE_LOG(LogTemp, Log, TEXT("LobbyLog: Registered Player Two. ID=%d"), PlayerId);
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("LobbyLog: Both player slots are already occupied."));
        return;
    }

    FPSGameState->UpdateMatchSubsystem();
    FPSGameState->OnLobbyPlayerArrayChanged.Broadcast();

    UE_LOG(LogTemp, Log, TEXT("LobbyLog: Registration complete. PlayerOne=%s (ID=%d), PlayerTwo=%s (ID=%d)"),
        *GetNameSafe(FPSGameState->PlayerOne),
        IsValid(FPSGameState->PlayerOne) ? FPSGameState->PlayerOne->GetPlayerId() : INDEX_NONE,
        *GetNameSafe(FPSGameState->PlayerTwo),
        IsValid(FPSGameState->PlayerTwo) ? FPSGameState->PlayerTwo->GetPlayerId() : INDEX_NONE);

    // If this is matchmaking, attempt to start match. Only succeeds if player count is reached.
    USteamSessionSubsystem* SteamSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

    if (IsValid(SteamSubsystem) && SteamSubsystem->IsCurrentSessionMatchmaking())
    {
        UE_LOG(LogTemp, Log, TEXT("LobbyLog: Matchmaking lobby detected. Checking automatic match start."));
        TryStartMatch();
    }
}

void AFPSLobbyGameMode::UnregisterPlayer(AFPSPlayerState* PlayerState)
{
    if (!IsValid(PlayerState))
    {
        return;
    }

    UMatchInstanceSubsystem* MatchSubsystem = GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

    if (!IsValid(MatchSubsystem) || !IsValid(FPSGameState))
    {
        return;
    }

    FMatchData& MatchData = MatchSubsystem->MatchData;

    const int32 PlayerId = PlayerState->GetPlayerId();

    if (MatchData.PlayerOneId == PlayerId)
    {
        MatchData.PlayerOneId = INDEX_NONE;
        MatchData.PlayerOne = nullptr;

        FPSGameState->PlayerOne = nullptr;

        UE_LOG(LogTemp, Log, TEXT("LobbyLog: Player One left. ID=%d"), PlayerId);
    }
    else if (MatchData.PlayerTwoId == PlayerId)
    {
        MatchData.PlayerTwoId = INDEX_NONE;
        MatchData.PlayerTwo = nullptr;

        FPSGameState->PlayerTwo = nullptr;

        UE_LOG(LogTemp, Log, TEXT("LobbyLog: Player Two left. ID=%d"), PlayerId);
    }

    FPSGameState->UpdateMatchSubsystem();
    FPSGameState->OnLobbyPlayerArrayChanged.Broadcast();
}

void AFPSLobbyGameMode::RequestStartMatch(AController* RequestingController)
{
    if (!HasAuthority() || bTravelStarted || !IsValid(FPSGameState))
    {
        return;
    }

    if (!IsValid(RequestingController))
    {
        return;
    }

    AFPSPlayerState* RequestingPlayerState = RequestingController->GetPlayerState<AFPSPlayerState>();

    if (!IsValid(RequestingPlayerState))
    {
        return;
    }

    // Player One is the lobby host.
    if (RequestingPlayerState != FPSGameState->PlayerOne)
    {
        UE_LOG(LogTemp, Warning, TEXT("LobbyLog: Non-host attempted to start the match."));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("LobbyLog: Host requested match start."));

    TryStartMatch();
}

void AFPSLobbyGameMode::TryStartMatch()
{
    if (bTravelStarted || !IsValid(FPSGameState))
    {
        return;
    }

    UMatchInstanceSubsystem* MatchSubsystem = GetGameInstance()->GetSubsystem<UMatchInstanceSubsystem>();

    if (!IsValid(MatchSubsystem))
    {
        return;
    }

    const FMatchData& MatchData = MatchSubsystem->MatchData;

    const bool bHasPlayerOne =
        MatchData.PlayerOneId != INDEX_NONE &&
        IsValid(FPSGameState->PlayerOne);

    const bool bHasPlayerTwo =
        MatchData.PlayerTwoId != INDEX_NONE &&
        IsValid(FPSGameState->PlayerTwo);

    if (!bHasPlayerOne || !bHasPlayerTwo)
    {
        UE_LOG(LogTemp, Log, TEXT("LobbyLog: Waiting for players. PlayerOne=%s PlayerTwo=%s"),
            bHasPlayerOne ? TEXT("Ready") : TEXT("Missing"),
            bHasPlayerTwo ? TEXT("Ready") : TEXT("Missing"));

        return;
    }

    UE_LOG(LogTemp, Log, TEXT("LobbyLog: Both players joined. Starting match."));

    TravelToFirstArena();
}

void AFPSLobbyGameMode::TravelToFirstArena()
{
    if (bTravelStarted)
    {
        return;
    }

    if (!IsValid(ArenaMapData))
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: ArenaMapData is not assigned."));
        return;
    }

    ReadyPlayers.Empty();

    // Display the menu-to-game loading screen. When the intro is done on all clients, the server travel is called.
    FPSGameState->SetLoadingScreenState(
        EMatchLoadingScreenType::ReturningToMenu,
        EMatchLoadingScreenPhase::Intro);
}

void AFPSLobbyGameMode::NotifyLoadingAnimationFinished(ALobbyPlayerController* PlayerController, EMatchLoadingScreenPhase FinishedPhase)
{
    if (!IsValid(PlayerController) || !IsValid(FPSGameState))
    {
        return;
    }

    if (FinishedPhase != FPSGameState->LoadingScreenPhase)
    {
        return;
    }

    if (ReadyPlayers.Contains(PlayerController))
    {
        return;
    }

    ReadyPlayers.Add(PlayerController);

    if (ReadyPlayers.Num() == 2 && FinishedPhase == EMatchLoadingScreenPhase::Intro)
    {
        ReadyPlayers.Empty();

        FPSGameState->SetLoadingScreenState(
            EMatchLoadingScreenType::ReturningToMenu,
            EMatchLoadingScreenPhase::Loading
        );

        FString ArenaMapPath;

        if (!ArenaMapData->GetRandomArenaMapPath(ArenaMapPath))
        {
            UE_LOG(LogTemp, Error, TEXT("LobbyLog: No valid arena maps found."));
            return;
        }

        UE_LOG(LogTemp, Log, TEXT("LobbyLog: Travelling to first arena: %s"), *ArenaMapPath);

        FPSGameState->MatchPhase = EMatchPhase::RoundStarting;
        FPSGameState->UpdateMatchSubsystem();

        bTravelStarted = true;

        if (!GetWorld()->ServerTravel(ArenaMapPath))
        {
            UE_LOG(LogTemp, Error, TEXT("LobbyLog: ServerTravel failed to start."));
            bTravelStarted = false;
        }
    }
}

