// Copyright Jacob Jones 2026


#include "Subsystems/SteamSessionSubsystem.h"

#include "OnlineSubsystem.h"
#include "OnlineSessionSettings.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlinePresenceInterface.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "OnlineSubsystemUtils.h"
#include "Online/OnlineSessionNames.h"
#include "Misc/ConfigCacheIni.h"
#include "Math/UnrealMathUtility.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

const FName USteamSessionSubsystem::SESSION_TYPE_KEY(TEXT("SESSION_TYPE"));
const FName USteamSessionSubsystem::MATCH_STATE_KEY(TEXT("MATCH_STATE"));
const FName USteamSessionSubsystem::ROOM_CODE_KEY(TEXT("ROOM_CODE"));
const FName USteamSessionSubsystem::GAME_VERSION_KEY(TEXT("GAME_VERSION"));

void USteamSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();

    if (!OnlineSubsystem)
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: No Online Subsystem found!"));
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Online Subsystem = %s"),
        *OnlineSubsystem->GetSubsystemName().ToString());

    SessionInterface = OnlineSubsystem->GetSessionInterface();
    FriendsInterface = OnlineSubsystem->GetFriendsInterface();
    IdentityInterface = OnlineSubsystem->GetIdentityInterface();

    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Failed to get Session Interface!"));
        return;
    }

    if (!FriendsInterface.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Friends Interface unavailable."));
    }

    if (!IdentityInterface.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Identity Interface unavailable."));
    }

    // Listen for accepted Steam session invitations.
    SessionInviteAcceptedDelegate =
        FOnSessionUserInviteAcceptedDelegate::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleSessionInviteAccepted
        );

    SessionInviteAcceptedDelegateHandle =
        SessionInterface->AddOnSessionUserInviteAcceptedDelegate_Handle(
            SessionInviteAcceptedDelegate
        );

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Session Interface initialized successfully."));
}

void USteamSessionSubsystem::Deinitialize()
{
    StopLobbyReconciliationTimer();

    if (SessionInterface.IsValid() &&
        SessionInviteAcceptedDelegateHandle.IsValid())
    {
        SessionInterface->ClearOnSessionUserInviteAcceptedDelegate_Handle(
            SessionInviteAcceptedDelegateHandle
        );

        SessionInviteAcceptedDelegateHandle.Reset();
    }

    SessionInterface.Reset();
    FriendsInterface.Reset();
    IdentityInterface.Reset();

    Super::Deinitialize();
}

#pragma region Create / Destroy Session
FString USteamSessionSubsystem::GenerateRoomCode() const
{
    static const TCHAR Characters[] = TEXT("23456789ABCDEFGHJKLMNPQRSTUVWXYZ");

    static constexpr int32 CodeLength = 6;
    static constexpr int32 CharacterCount = UE_ARRAY_COUNT(Characters) - 1;

    FString RoomCode;
    RoomCode.Reserve(CodeLength);

    for (int32 i = 0; i < CodeLength; i++)
    {
        const int32 RandomIndex = FMath::RandRange(0, CharacterCount - 1);
        RoomCode.AppendChar(Characters[RandomIndex]);
    }

    return RoomCode;
}

void USteamSessionSubsystem::HostSession(int32 NumPublicConnections)
{
    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SteamSessionSubsystem: Cannot host. SessionInterface is invalid."));
        return;
    }

    HostedRoomCode = GenerateRoomCode();

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Generated room code: %s"),
        *HostedRoomCode);

    CreateSessionInternal(
        NumPublicConnections,
        ESteamSessionType::PlayerHosted,
        HostedRoomCode
    );
}

void USteamSessionSubsystem::CreateSessionInternal(int32 NumPublicConnections, ESteamSessionType SessionType, const FString& RoomCode)
{
    bCreatingMatchmakingSession = false;

    if (bCancelingToMainMenu)
    {
        return;
    }

    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Session Interface is invalid!"));

        OnHostSessionComplete.Broadcast(false);
        return;
    }

    // Warn us if we aren't actually using Steam yet.
    IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();

    if (OnlineSubsystem && OnlineSubsystem->GetSubsystemName() != FName("STEAM"))
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Hosting with %s instead of Steam!"), *OnlineSubsystem->GetSubsystemName().ToString());
    }

    const FName SessionName = FName(TEXT("GameSession"));

    // Check for an existing session.
    if (SessionInterface->GetNamedSession(SessionName))
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Session already exists!"));

        OnHostSessionComplete.Broadcast(false);
        return;
    }

    bCreatingMatchmakingSession = (SessionType == ESteamSessionType::Matchmaking);

    // Configure session settings.
    FOnlineSessionSettings SessionSettings;

    SessionSettings.bIsLANMatch = false;
    SessionSettings.NumPublicConnections = NumPublicConnections;
    SessionSettings.NumPrivateConnections = 0;

    SessionSettings.bShouldAdvertise = true;
    SessionSettings.bAllowJoinInProgress = true;
    SessionSettings.bAllowInvites = (SessionType == ESteamSessionType::PlayerHosted);

    SessionSettings.bUsesPresence = true;
    SessionSettings.bUseLobbiesIfAvailable = true;

    SessionSettings.bAllowJoinViaPresence = (SessionType == ESteamSessionType::PlayerHosted);
    SessionSettings.bAllowJoinViaPresenceFriendsOnly = false;

    // Advertise session metadata through Steam.
    SessionSettings.Set(
        SESSION_TYPE_KEY,
        SessionType == ESteamSessionType::PlayerHosted
        ? FString(TEXT("PlayerHosted"))
        : FString(TEXT("Matchmaking")),
        EOnlineDataAdvertisementType::ViaOnlineServiceAndPing
    );

    SessionSettings.Set(
        MATCH_STATE_KEY,
        FString(TEXT("Waiting")),
        EOnlineDataAdvertisementType::ViaOnlineServiceAndPing
    );

    const FString AdvertisedRoomCode =
        SessionType == ESteamSessionType::PlayerHosted
        ? RoomCode
        : FString("MM_INTERNAL_ONLY");

    SessionSettings.Set(
        ROOM_CODE_KEY,
        AdvertisedRoomCode,
        EOnlineDataAdvertisementType::ViaOnlineServiceAndPing
    );

    SessionSettings.Set(
        GAME_VERSION_KEY,
        GetGameVersion(),
        EOnlineDataAdvertisementType::ViaOnlineServiceAndPing
    );

    // Bind completion delegate.
    CreateSessionCompleteDelegate = FOnCreateSessionCompleteDelegate::CreateUObject(this, &USteamSessionSubsystem::HandleCreateSessionComplete);

    CreateSessionCompleteDelegateHandle =
        SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
            CreateSessionCompleteDelegate
        );

    // Request session creation.
    const bool bStarted = SessionInterface->CreateSession(0, SessionName, SessionSettings);

    if (!bStarted)
    {
        SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegateHandle);

        CreateSessionCompleteDelegateHandle.Reset();

        bCreatingMatchmakingSession = false;

        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: CreateSession request failed to start!"));

        OnHostSessionComplete.Broadcast(false);
    }
}

void USteamSessionSubsystem::DestroySession()
{
    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Cannot destroy session. Session Interface is invalid."));

        if (bPendingLobbyReconciliationJoin)
        {
            FinishLobbyReconciliationHandoff(false);
        }

        OnDestroySessionComplete.Broadcast(false);
        return;
    }

    const FName SessionName = FName(TEXT("GameSession"));

    if (!SessionInterface->GetNamedSession(SessionName))
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: No active session to destroy."));

        if (bPendingLobbyReconciliationJoin)
        {
            FinishLobbyReconciliationHandoff(true);
        }

        // Nothing exists to destroy, so cleanup is effectively complete.
        OnDestroySessionComplete.Broadcast(true);
        return;
    }

    DestroySessionCompleteDelegate =
        FOnDestroySessionCompleteDelegate::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleDestroySessionComplete
        );

    DestroySessionCompleteDelegateHandle =
        SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
            DestroySessionCompleteDelegate
        );

    const bool bStarted = SessionInterface->DestroySession(SessionName);

    if (!bStarted)
    {
        SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(
            DestroySessionCompleteDelegateHandle
        );

        DestroySessionCompleteDelegateHandle.Reset();

        if (bPendingJoinCleanup)
        {
            FinishFailedJoinCleanup(false);
        }

        if (bPendingLobbyReconciliationJoin)
        {
            FinishLobbyReconciliationHandoff(false);
        }

        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: DestroySession request failed to start."));
        OnDestroySessionComplete.Broadcast(false);
    }
}

void USteamSessionSubsystem::HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
    StopLobbyReconciliationTimer();
    bHostingMatchmakingLobby = false;

    SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteDelegateHandle);
    DestroySessionCompleteDelegateHandle.Reset();

    if (bWasSuccessful)
    {
        HostedRoomCode.Empty();
    }

    if (bCancelingToMainMenu)
    {
        if (!bWasSuccessful)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("SteamSessionSubsystem: Session destruction failed while returning to menu. Returning anyway."));
        }

        OnDestroySessionComplete.Broadcast(bWasSuccessful);

        FinishCancelAndReturnToMainMenu();
        return;
    }

    if (bPendingJoinCleanup)
    {
        FinishFailedJoinCleanup(bWasSuccessful);
    }

    if (bPendingLobbyReconciliationJoin)
    {
        FinishLobbyReconciliationHandoff(bWasSuccessful);
    }

    OnDestroySessionComplete.Broadcast(bWasSuccessful);
}

void USteamSessionSubsystem::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
    SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegateHandle);

    CreateSessionCompleteDelegateHandle.Reset();

    const bool bWasMatchmakingSession = bCreatingMatchmakingSession;
    bCreatingMatchmakingSession = false;

    if (bCancelingToMainMenu)
    {
        ContinueCancelAndReturnToMainMenu();
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: CreateSessionComplete. Session=%s Success=%s"),
        *SessionName.ToString(),
        bWasSuccessful ? TEXT("TRUE") : TEXT("FALSE")
    );

    if (bWasSuccessful && bWasMatchmakingSession)
    {
        bHostingMatchmakingLobby = true;
        UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Matchmaking lobby created. Starting reconciliation timer."));
        StartLobbyReconciliationTimer();
    }

    OnHostSessionComplete.Broadcast(bWasSuccessful);
}
#pragma endregion

#pragma region Matchmaking
void USteamSessionSubsystem::FindMatch()
{
    MatchmakingJoinRetryCount = 0;

    UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Starting matchmaking."));

    StartMatchmakingSearch();
}

void USteamSessionSubsystem::StartMatchmakingSearch()
{
    if (bCancelingToMainMenu)
    {
        return;
    }

    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Cannot start matchmaking. Session interface is invalid."));

        OnMatchmakingFailed.Broadcast(TEXT("Session interface is unavailable."));

        return;
    }

    const FName SessionName = FName(TEXT("GameSession"));

    // Don't start matchmaking if we already have a session.
    if (SessionInterface->GetNamedSession(SessionName))
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Cannot start matchmaking while already in a session."));
        return;
    }

    // Prevent overlapping session searches.
    if (FindSessionsCompleteDelegateHandle.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: A session search is already in progress."));
        return;
    }

    bSearchingForMatchmaking = true;

    SessionSearch = MakeShared<FOnlineSessionSearch>();
    SessionSearch->bIsLanQuery = false;
    SessionSearch->MaxSearchResults = 100;

    SessionSearch->QuerySettings.Set(
        SEARCH_LOBBIES,
        true,
        EOnlineComparisonOp::Equals
    );

    SessionSearch->QuerySettings.Set(
        SESSION_TYPE_KEY,
        FString(TEXT("Matchmaking")),
        EOnlineComparisonOp::Equals
    );

    SessionSearch->QuerySettings.Set(
        MATCH_STATE_KEY,
        FString(TEXT("Waiting")),
        EOnlineComparisonOp::Equals
    );

    SessionSearch->QuerySettings.Set(
        GAME_VERSION_KEY,
        GetGameVersion(),
        EOnlineComparisonOp::Equals
    );

    FindSessionsCompleteDelegate =
        FOnFindSessionsCompleteDelegate::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleFindSessionsComplete
        );

    FindSessionsCompleteDelegateHandle =
        SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegate
        );

    const bool bSearchStarted = SessionInterface->FindSessions(
        0,
        SessionSearch.ToSharedRef()
    );

    if (!bSearchStarted)
    {
        SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegateHandle
        );

        FindSessionsCompleteDelegateHandle.Reset();
        bSearchingForMatchmaking = false;

        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Failed to start matchmaking search."));
        OnMatchmakingFailed.Broadcast(TEXT("Failed to start matchmaking search."));
    }
    else
    {
        UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Searching for available matchmaking lobbies."));
    }
}

void USteamSessionSubsystem::HandleMatchmakingJoinFailure(const FString& ErrorMessage)
{
    if (bCancelingToMainMenu)
    {
        return;
    }

    if (MatchmakingJoinRetryCount >= MaxMatchmakingJoinRetries)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("SteamSessionSubsystem: Matchmaking exhausted %d retries. Creating a new lobby. %s"),
            MatchmakingJoinRetryCount,
            *ErrorMessage
        );

        MatchmakingJoinRetryCount = 0;

        const FName SessionName(TEXT("GameSession"));

        // We can only create a replacement lobby if no session remains.
        if (SessionInterface.IsValid() &&
            !SessionInterface->GetNamedSession(SessionName))
        {
            CreateSessionInternal(
                2,
                ESteamSessionType::Matchmaking,
                FString()
            );
        }
        else
        {
            UE_LOG(
                LogTemp,
                Error,
                TEXT("SteamSessionSubsystem: Cannot create replacement matchmaking lobby because a session still exists or the interface is invalid.")
            );

            OnMatchmakingFailed.Broadcast(ErrorMessage);
        }

        return;
    }

    ++MatchmakingJoinRetryCount;

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("SteamSessionSubsystem: Matchmaking retry %d/%d. %s"),
        MatchmakingJoinRetryCount,
        MaxMatchmakingJoinRetries,
        *ErrorMessage
    );

    StartMatchmakingSearch();
}
#pragma endregion

#pragma region Matchmaking Lobby Reconcilation
void USteamSessionSubsystem::StartLobbyReconciliationTimer()
{
    if (!GetWorld())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Cannot start reconciliation timer. World is invalid."));
        return;
    }

    StopLobbyReconciliationTimer();

    const float InitialDelay = FMath::FRandRange(5.0f, 10.0f);

    GetWorld()->GetTimerManager().SetTimer(
        LobbyReconciliationTimerHandle,
        this,
        &USteamSessionSubsystem::CheckForOtherMatchmakingLobbies,
        LobbyReconciliationInterval,
        true,
        InitialDelay
    );

    UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Lobby reconciliation scheduled. Initial delay=%.2f seconds, interval=%.2f seconds."), InitialDelay, LobbyReconciliationInterval);
}

void USteamSessionSubsystem::StopLobbyReconciliationTimer()
{
    if (GetWorld() && LobbyReconciliationTimerHandle.IsValid())
    {
        GetWorld()->GetTimerManager().ClearTimer(
            LobbyReconciliationTimerHandle
        );
    }
}

void USteamSessionSubsystem::CheckForOtherMatchmakingLobbies()
{
    if (!bHostingMatchmakingLobby || !SessionInterface.IsValid())
    {
        return;
    }

    const FName SessionName(TEXT("GameSession"));

    if (!SessionInterface->GetNamedSession(SessionName))
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("SteamSessionSubsystem: Reconciliation stopped because the matchmaking session no longer exists.")
        );

        StopLobbyReconciliationTimer();
        bHostingMatchmakingLobby = false;
        return;
    }

    // Do not overlap any existing session search.
    if (FindSessionsCompleteDelegateHandle.IsValid() ||
        bSearchingByRoomCode ||
        bSearchingForMatchmaking ||
        bSearchingForLobbyReconciliation)
    {
        return;
    }

    bSearchingForLobbyReconciliation = true;

    SessionSearch = MakeShared<FOnlineSessionSearch>();
    SessionSearch->bIsLanQuery = false;
    SessionSearch->MaxSearchResults = 100;

    SessionSearch->QuerySettings.Set(
        SEARCH_LOBBIES,
        true,
        EOnlineComparisonOp::Equals
    );

    SessionSearch->QuerySettings.Set(
        SESSION_TYPE_KEY,
        FString(TEXT("Matchmaking")),
        EOnlineComparisonOp::Equals
    );

    SessionSearch->QuerySettings.Set(
        MATCH_STATE_KEY,
        FString(TEXT("Waiting")),
        EOnlineComparisonOp::Equals
    );

    SessionSearch->QuerySettings.Set(
        GAME_VERSION_KEY,
        GetGameVersion(),
        EOnlineComparisonOp::Equals
    );

    FindSessionsCompleteDelegate =
        FOnFindSessionsCompleteDelegate::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleFindSessionsComplete
        );

    FindSessionsCompleteDelegateHandle =
        SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegate
        );

    const bool bStarted = SessionInterface->FindSessions(
        0,
        SessionSearch.ToSharedRef()
    );

    if (!bStarted)
    {
        SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegateHandle
        );

        FindSessionsCompleteDelegateHandle.Reset();
        bSearchingForLobbyReconciliation = false;

        UE_LOG(
            LogTemp,
            Warning,
            TEXT("SteamSessionSubsystem: Failed to start lobby reconciliation search.")
        );

        return;
    }

    UE_LOG(
        LogTemp,
        Log,
        TEXT("SteamSessionSubsystem: Searching for other available matchmaking lobbies.")
    );
}

void USteamSessionSubsystem::HandleLobbyReconciliationSearchComplete(bool bWasSuccessful)
{
    bSearchingForLobbyReconciliation = false;

    if (!bWasSuccessful || !SessionSearch.IsValid())
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("SteamSessionSubsystem: Lobby reconciliation search failed.")
        );
        return;
    }

    if (!IdentityInterface.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Cannot reconcile lobbies. Identity interface is invalid."));
        return;
    }

    const TSharedPtr<const FUniqueNetId> LocalUserId =
        IdentityInterface->GetUniquePlayerId(0);

    if (!LocalUserId.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Cannot reconcile lobbies. Local Steam ID is invalid."));
        return;
    }

    const FString LocalSteamId = LocalUserId->ToString();

    FString BestCandidateSteamId;
    FOnlineSessionSearchResult BestCandidate;
    bool bFoundBetterLobby = false;

    for (const FOnlineSessionSearchResult& SearchResult : SessionSearch->SearchResults)
    {
        if (!SearchResult.IsValid())
        {
            continue;
        }

        FString SessionType;
        FString MatchState;
        FString GameVersion;

        if (!SearchResult.Session.SessionSettings.Get(
            SESSION_TYPE_KEY, SessionType) ||
            SessionType != TEXT("Matchmaking"))
        {
            continue;
        }

        if (!SearchResult.Session.SessionSettings.Get(
            MATCH_STATE_KEY, MatchState) ||
            MatchState != TEXT("Waiting"))
        {
            continue;
        }

        if (!SearchResult.Session.SessionSettings.Get(
            GAME_VERSION_KEY, GameVersion) ||
            GameVersion != GetGameVersion())
        {
            continue;
        }

        if (SearchResult.Session.NumOpenPublicConnections <= 0)
        {
            continue;
        }

        const FString CandidateSteamId = SearchResult.Session.OwningUserId->ToString();

        // Ignore our own lobby.
        if (CandidateSteamId == LocalSteamId)
        {
            continue;
        }

        // Only consider lobbies whose owner has priority over us.
        if (CandidateSteamId >= LocalSteamId)
        {
            continue;
        }

        if (!bFoundBetterLobby ||
            CandidateSteamId < BestCandidateSteamId)
        {
            BestCandidateSteamId = CandidateSteamId;
            BestCandidate = SearchResult;
            bFoundBetterLobby = true;
        }
    }

    if (bFoundBetterLobby)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("SteamSessionSubsystem: Another matchmaking lobby has priority. LocalSteamID=%s PreferredSteamID=%s Lobby=%s"),
            *LocalSteamId,
            *BestCandidateSteamId,
            *BestCandidate.GetSessionIdStr()
        );

        BeginLobbyReconciliationHandoff(BestCandidate);
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: This lobby retains host priority. LocalSteamID=%s"), *LocalSteamId);
}

void USteamSessionSubsystem::BeginLobbyReconciliationHandoff(const FOnlineSessionSearchResult& TargetSession)
{
    if (bPendingLobbyReconciliationJoin || !TargetSession.IsValid())
    {
        return;
    }

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("SteamSessionSubsystem: Beginning matchmaking lobby handoff. Target=%s"),
        *TargetSession.GetSessionIdStr()
    );

    // Preserve the target before destroying our current session.
    PendingReconciliationTarget = TargetSession;
    bPendingLobbyReconciliationJoin = true;

    // No more reconciliation searches while handing off.
    StopLobbyReconciliationTimer();

    // Destroy our current lobby first. Steam only allows one active session.
    DestroySession();
}

void USteamSessionSubsystem::FinishLobbyReconciliationHandoff(bool bDestroySucceeded)
{
    if (!bPendingLobbyReconciliationJoin)
    {
        return;
    }

    bPendingLobbyReconciliationJoin = false;

    if (!bDestroySucceeded)
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Failed to destroy matchmaking lobby during handoff."));

        PendingReconciliationTarget = FOnlineSessionSearchResult();

        const FName SessionName(TEXT("GameSession"));

        const bool bOriginalSessionStillExists = SessionInterface.IsValid() && SessionInterface->GetNamedSession(SessionName);

        if (bOriginalSessionStillExists)
        {
            // We are still hosting our original lobby.
            bHostingMatchmakingLobby = true;
            StartLobbyReconciliationTimer();
        }
        else
        {
            // The old lobby is gone, so resume matchmaking recovery.
            bHostingMatchmakingLobby = false;
            HandleMatchmakingJoinFailure(TEXT("The previous matchmaking lobby could not be destroyed and is no longer available."));
        }

        return;
    }

    UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Previous lobby destroyed. Joining preferred matchmaking lobby."));

    bHostingMatchmakingLobby = false;

    // Give the existing matchmaking retry system responsibility for failures.
    bJoiningMatchmaking = true;
    MatchmakingJoinRetryCount = 0;

    const FOnlineSessionSearchResult TargetSession = PendingReconciliationTarget;

    PendingReconciliationTarget = FOnlineSessionSearchResult();

    JoinSessionInternal(TargetSession, 0);
}
#pragma endregion

#pragma region Find Session
void USteamSessionSubsystem::FindSessions(int32 MaxSearchResults)
{
    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: Session Interface is invalid!"));

        TArray<FSteamSessionInfo> EmptyResults;
        OnSessionsFound.Broadcast(false, EmptyResults);
        return;
    }

    // Create a new search object.
    SessionSearch = MakeShared<FOnlineSessionSearch>();

    SessionSearch->bIsLanQuery = false;
    SessionSearch->MaxSearchResults = MaxSearchResults;

    // Search for presence-enabled sessions.
    SessionSearch->QuerySettings.Set(
        SEARCH_LOBBIES,
        true,
        EOnlineComparisonOp::Equals
    );

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Starting session search..."));

    // Bind completion delegate.
    FindSessionsCompleteDelegate =
        FOnFindSessionsCompleteDelegate::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleFindSessionsComplete
        );

    FindSessionsCompleteDelegateHandle =
        SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegate
        );

    // Start search.
    const bool bStarted = SessionInterface->FindSessions(
        0,
        SessionSearch.ToSharedRef()
    );

    if (!bStarted)
    {
        SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegateHandle
        );

        FindSessionsCompleteDelegateHandle.Reset();

        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: FindSessions request failed to start!"));

        TArray<FSteamSessionInfo> EmptyResults;
        OnSessionsFound.Broadcast(false, EmptyResults);
    }
}

void USteamSessionSubsystem::FindSessionByRoomCode(const FString& RoomCode)
{
    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: Session Interface is invalid!"));

        OnRoomCodeSearchComplete.Broadcast(
            ERoomCodeSearchResult::SearchFailed
        );

        return;
    }

    // Normalize input.
    RequestedRoomCode = RoomCode.ToUpper();
    RequestedRoomCode.ReplaceInline(TEXT(" "), TEXT(""));
    RequestedRoomCode.ReplaceInline(TEXT("-"), TEXT(""));

    if (RequestedRoomCode.Len() != 6)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SteamSessionSubsystem: Room code must be six characters."));

        OnRoomCodeSearchComplete.Broadcast(
            ERoomCodeSearchResult::RoomNotFound
        );

        return;
    }

    if (RequestedRoomCode.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SteamSessionSubsystem: Empty room code supplied."));

        OnRoomCodeSearchComplete.Broadcast(
            ERoomCodeSearchResult::RoomNotFound
        );

        return;
    }

    // Don't start another search if one is already in progress.
    if (FindSessionsCompleteDelegateHandle.IsValid())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SteamSessionSubsystem: Session search already in progress."));

        OnRoomCodeSearchComplete.Broadcast(
            ERoomCodeSearchResult::SearchFailed
        );

        return;
    }

    bSearchingByRoomCode = true;

    SessionSearch = MakeShared<FOnlineSessionSearch>();

    SessionSearch->bIsLanQuery = false;
    SessionSearch->MaxSearchResults = 100;

    SessionSearch->QuerySettings.Set(
        SEARCH_LOBBIES,
        true,
        EOnlineComparisonOp::Equals
    );

    SessionSearch->QuerySettings.Set(
        ROOM_CODE_KEY,
        RequestedRoomCode,
        EOnlineComparisonOp::Equals
    );

    UE_LOG(LogTemp, Warning,
        TEXT("RoomCodeDebug: Query settings:"));

    for (const TPair<FName, FOnlineSessionSearchParam>& Param :
        SessionSearch->QuerySettings.SearchParams)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("RoomCodeDebug: Key=%s Value=%s Comparison=%d"),
            *Param.Key.ToString(),
            *Param.Value.Data.ToString(),
            static_cast<int32>(Param.Value.ComparisonOp));
    }

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Searching for room code %s"),
        *RequestedRoomCode
    );

    FindSessionsCompleteDelegate =
        FOnFindSessionsCompleteDelegate::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleFindSessionsComplete
        );

    FindSessionsCompleteDelegateHandle =
        SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegate
        );

    const bool bStarted = SessionInterface->FindSessions(
        0,
        SessionSearch.ToSharedRef()
    );

    if (!bStarted)
    {
        SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
            FindSessionsCompleteDelegateHandle
        );

        FindSessionsCompleteDelegateHandle.Reset();

        bSearchingByRoomCode = false;

        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: Room code search failed to start."));

        OnRoomCodeSearchComplete.Broadcast(
            ERoomCodeSearchResult::SearchFailed
        );
    }
}

void USteamSessionSubsystem::HandleFindSessionsComplete(bool bWasSuccessful)
{
    SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteDelegateHandle);

    FindSessionsCompleteDelegateHandle.Reset();

    if (bCancelingToMainMenu)
    {
        bSearchingForMatchmaking = false;
        bSearchingByRoomCode = false;
        bSearchingForLobbyReconciliation = false;

        ContinueCancelAndReturnToMainMenu();
        return;
    }

    if (bSearchingForLobbyReconciliation)
    {
        HandleLobbyReconciliationSearchComplete(bWasSuccessful);
        return;
    }

#pragma region Found Via Room Code
    if (bSearchingByRoomCode)
    {
        bSearchingByRoomCode = false;

        if (!bWasSuccessful || !SessionSearch.IsValid())
        {
            UE_LOG(LogTemp, Error,
                TEXT("SteamSessionSubsystem: Room code search failed."));

            OnRoomCodeSearchComplete.Broadcast(
                ERoomCodeSearchResult::SearchFailed
            );

            return;
        }

        UE_LOG(LogTemp, Warning,
            TEXT("RoomCodeDebug: Raw Steam results: %d"),
            SessionSearch->SearchResults.Num());

        for (int32 i = 0; i < SessionSearch->SearchResults.Num(); ++i)
        {
            const FOnlineSessionSearchResult& Result =
                SessionSearch->SearchResults[i];

            FString RoomCode;
            FString SessionType;
            FString MatchState;
            FString GameVersion;

            Result.Session.SessionSettings.Get(ROOM_CODE_KEY, RoomCode);
            Result.Session.SessionSettings.Get(SESSION_TYPE_KEY, SessionType);
            Result.Session.SessionSettings.Get(MATCH_STATE_KEY, MatchState);
            Result.Session.SessionSettings.Get(GAME_VERSION_KEY, GameVersion);

            UE_LOG(LogTemp, Warning,
                TEXT("RoomCodeDebug: Result[%d] Valid=%s Lobby=%s RoomCode=%s Type=%s State=%s Version=%s"),
                i,
                Result.IsValid() ? TEXT("TRUE") : TEXT("FALSE"),
                *Result.GetSessionIdStr(),
                *RoomCode,
                *SessionType,
                *MatchState,
                *GameVersion);
        }

        TArray<FOnlineSessionSearchResult> MatchingSessions;

        for (const FOnlineSessionSearchResult& SearchResult :
            SessionSearch->SearchResults)
        {
            if (!SearchResult.IsValid())
            {
                continue;
            }

            // Session type.
            FString SessionTypeString;

            if (!SearchResult.Session.SessionSettings.Get(
                SESSION_TYPE_KEY,
                SessionTypeString))
            {
                continue;
            }

            if (SessionTypeString != TEXT("PlayerHosted"))
            {
                continue;
            }

            // Game version.
            FString SessionVersion;

            if (!SearchResult.Session.SessionSettings.Get(
                GAME_VERSION_KEY,
                SessionVersion))
            {
                continue;
            }

            if (SessionVersion != GetGameVersion())
            {
                continue;
            }

            // Match state.
            FString MatchStateString;

            if (!SearchResult.Session.SessionSettings.Get(
                MATCH_STATE_KEY,
                MatchStateString))
            {
                continue;
            }

            if (MatchStateString != TEXT("Waiting"))
            {
                continue;
            }

            // Capacity.
            if (SearchResult.Session.NumOpenPublicConnections <= 0)
            {
                continue;
            }

            // Room code.
            FString FoundRoomCode;

            if (!SearchResult.Session.SessionSettings.Get(
                ROOM_CODE_KEY,
                FoundRoomCode))
            {
                continue;
            }

            FoundRoomCode.ToUpperInline();
            FoundRoomCode.ReplaceInline(TEXT(" "), TEXT(""));
            FoundRoomCode.ReplaceInline(TEXT("-"), TEXT(""));

            if (FoundRoomCode != RequestedRoomCode)
            {
                continue;
            }

            MatchingSessions.Add(SearchResult);
        }

        UE_LOG(LogTemp, Log,
            TEXT("SteamSessionSubsystem: Room code search completed. Matches=%d"),
            MatchingSessions.Num()
        );

        if (MatchingSessions.Num() == 0)
        {
            OnRoomCodeSearchComplete.Broadcast(
                ERoomCodeSearchResult::RoomNotFound
            );

            return;
        }

        if (MatchingSessions.Num() > 1)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("SteamSessionSubsystem: Multiple lobbies found for room code %s"),
                *RequestedRoomCode
            );

            OnRoomCodeSearchComplete.Broadcast(
                ERoomCodeSearchResult::MultipleRoomsFound
            );

            return;
        }

        OnRoomCodeSearchComplete.Broadcast(
            ERoomCodeSearchResult::RoomFound
        );

        bJoiningMatchmaking = false;
        JoinSessionInternal(
            MatchingSessions[0],
            0
        );

        return;
    }
#pragma endregion

#pragma region Found Via Matchmaking
    if (bSearchingForMatchmaking)
    {
        bSearchingForMatchmaking = false;

        if (!bWasSuccessful || !SessionSearch.IsValid())
        {
            UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Matchmaking search failed."));

            OnMatchmakingFailed.Broadcast(TEXT("Matchmaking search did not complete successfully."));
            return;
        }

        FOnlineSessionSearchResult BestMatch;
        bool bFoundMatch = false;

        for (const FOnlineSessionSearchResult& SearchResult : SessionSearch->SearchResults)
        {
            if (!SearchResult.IsValid())
            {
                continue;
            }

            FString SessionType;
            FString MatchState;
            FString GameVersion;

            const bool bHasSessionType = SearchResult.Session.SessionSettings.Get(SESSION_TYPE_KEY, SessionType);

            const bool bHasMatchState = SearchResult.Session.SessionSettings.Get(MATCH_STATE_KEY, MatchState);

            const bool bHasGameVersion = SearchResult.Session.SessionSettings.Get(GAME_VERSION_KEY, GameVersion);

            if (!bHasSessionType || SessionType != TEXT("Matchmaking"))
            {
                continue;
            }

            if (!bHasMatchState || MatchState != TEXT("Waiting"))
            {
                continue;
            }

            if (!bHasGameVersion || GameVersion != GetGameVersion())
            {
                continue;
            }

            // The lobby must have room for another player.
            if (SearchResult.Session.NumOpenPublicConnections <= 0)
            {
                continue;
            }

            // Prefer the lobby with the lowest ping.
            if (!bFoundMatch || SearchResult.PingInMs < BestMatch.PingInMs)
            {
                BestMatch = SearchResult;
                bFoundMatch = true;
            }
        }

        if (bFoundMatch)
        {
            UE_LOG(
                LogTemp,
                Log,
                TEXT("SteamSessionSubsystem: Found matchmaking lobby. Ping=%d ms. Joining..."),
                BestMatch.PingInMs
            );

            bJoiningMatchmaking = true;
            JoinSessionInternal(BestMatch, 0);
            return;
        }

        UE_LOG(
            LogTemp,
            Log,
            TEXT("SteamSessionSubsystem: No available matchmaking lobbies found. Creating a new lobby.")
        );

        CreateSessionInternal(
            2,
            ESteamSessionType::Matchmaking,
            FString()
        );

        return;
    }
#pragma endregion

    TArray<FSteamSessionInfo> FoundSessions;

    if (bWasSuccessful && SessionSearch.IsValid())
    {
        const TArray<FOnlineSessionSearchResult>& SearchResults =
            SessionSearch->SearchResults;

        for (int32 i = 0; i < SearchResults.Num(); i++)
        {
            FOnlineSessionSearchResult& SearchResult = SessionSearch->SearchResults[i];

            FSteamSessionInfo SessionInfo;

            SessionInfo.SearchResultIndex = i;
            SessionInfo.HostName = SearchResult.Session.OwningUserName;

            SessionInfo.MaxPlayers = SearchResult.Session.SessionSettings.NumPublicConnections;

            SessionInfo.OpenPublicConnections = SearchResult.Session.NumOpenPublicConnections;

            SessionInfo.CurrentPlayers = SessionInfo.MaxPlayers - SessionInfo.OpenPublicConnections;

            SessionInfo.PingInMs = SearchResult.PingInMs;

            // Read session type.
            FString SessionTypeString;

            if (SearchResult.Session.SessionSettings.Get(
                SESSION_TYPE_KEY,
                SessionTypeString))
            {
                if (SessionTypeString == TEXT("Matchmaking"))
                {
                    SessionInfo.SessionType = ESteamSessionType::Matchmaking;
                }
                else
                {
                    SessionInfo.SessionType = ESteamSessionType::PlayerHosted;
                }
            }

            // Read match state.
            FString MatchStateString;

            if (SearchResult.Session.SessionSettings.Get(
                MATCH_STATE_KEY,
                MatchStateString))
            {
                if (MatchStateString == TEXT("InProgress"))
                {
                    SessionInfo.MatchState = ESteamMatchState::InProgress;
                }
                else
                {
                    SessionInfo.MatchState = ESteamMatchState::Waiting;
                }
            }

            // Read room code.
            SearchResult.Session.SessionSettings.Get(
                ROOM_CODE_KEY,
                SessionInfo.RoomCode
            );

            SearchResult.Session.SessionSettings.Get(
                GAME_VERSION_KEY,
                SessionInfo.GameVersion
            );

            FoundSessions.Add(SessionInfo);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Search completed. Success=%s Found=%d"),
        bWasSuccessful ? TEXT("TRUE") : TEXT("FALSE"),
        FoundSessions.Num()
    );

    OnSessionsFound.Broadcast(bWasSuccessful, FoundSessions);
}
#pragma endregion

#pragma region Join Session
void USteamSessionSubsystem::JoinSession(int32 SessionIndex)
{
    if (!SessionSearch.IsValid() ||
        !SessionSearch->SearchResults.IsValidIndex(SessionIndex))
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: Invalid session search result index: %d"),
            SessionIndex);

        OnJoinSessionComplete.Broadcast(false);
        return;
    }

    bJoiningMatchmaking = false;
    JoinSessionInternal(SessionSearch->SearchResults[SessionIndex], 0);
}

void USteamSessionSubsystem::JoinSessionInternal(
    const FOnlineSessionSearchResult& SearchResult,
    int32 LocalUserNum)
{
    if (bCancelingToMainMenu)
    {
        return;
    }

    if (!SessionInterface.IsValid() || !SearchResult.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Invalid session interface or search result."));

        const bool bWasMatchmakingJoin = bJoiningMatchmaking;
        bJoiningMatchmaking = false;

        if (bWasMatchmakingJoin)
        {
            HandleMatchmakingJoinFailure(TEXT("The matchmaking session result was invalid."));
        }
        else
        {
            OnJoinSessionComplete.Broadcast(false);
        }

        return;
    }

    if (!IsSessionVersionCompatible(SearchResult))
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Cannot join session. Version mismatch. Local=%s"), *GetGameVersion());

        const bool bWasMatchmakingJoin = bJoiningMatchmaking;
        bJoiningMatchmaking = false;

        if (bWasMatchmakingJoin)
        {
            HandleMatchmakingJoinFailure(TEXT("The matchmaking lobby has an incompatible game version."));
        }
        else
        {
            OnJoinSessionComplete.Broadcast(false);
        }

        return;
    }

    const FName SessionName = FName(TEXT("GameSession"));

    JoinSessionCompleteDelegate =
        FOnJoinSessionCompleteDelegate::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleJoinSessionComplete
        );

    JoinSessionCompleteDelegateHandle =
        SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
            JoinSessionCompleteDelegate
        );

    const bool bStarted = SessionInterface->JoinSession(
        LocalUserNum,
        SessionName,
        SearchResult
    );

    if (!bStarted)
    {
        SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteDelegateHandle);

        JoinSessionCompleteDelegateHandle.Reset();

        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: JoinSession request failed to start!"));

        const bool bWasMatchmakingJoin = bJoiningMatchmaking;
        bJoiningMatchmaking = false;

        if (bWasMatchmakingJoin)
        {
            HandleMatchmakingJoinFailure(TEXT("The matchmaking join request failed to start."));
        }
        else
        {
            OnJoinSessionComplete.Broadcast(false);
        }
    }
}

void USteamSessionSubsystem::HandleJoinSessionComplete(
    FName SessionName,
    EOnJoinSessionCompleteResult::Type Result)
{
    SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteDelegateHandle);

    JoinSessionCompleteDelegateHandle.Reset();

    const bool bWasMatchmakingJoin = bJoiningMatchmaking;
    bJoiningMatchmaking = false;

    if (bCancelingToMainMenu)
    {
        ContinueCancelAndReturnToMainMenu();
        return;
    }

    if (Result != EOnJoinSessionCompleteResult::Success)
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Join failed. Result=%d"), static_cast<int32>(Result));

        if (bWasMatchmakingJoin)
        {
            HandleMatchmakingJoinFailure(TEXT("Failed to join the matchmaking lobby."));
            return;
        }

        OnJoinSessionComplete.Broadcast(false);
        return;
    }

    // Get the connection address.
    FString ConnectString;

    if (!SessionInterface->GetResolvedConnectString(SessionName, ConnectString))
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Failed to resolve connection string!"));

        BeginFailedJoinCleanup(
            bWasMatchmakingJoin,
            TEXT("Failed to resolve the matchmaking connection string.")
        );

        return;
    }

    // Find the local player controller.
    UWorld* World = GetWorld();

    APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;

    if (!PlayerController)
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Could not find PlayerController!"));

        BeginFailedJoinCleanup(
            bWasMatchmakingJoin,
            TEXT("Could not find a PlayerController after joining the matchmaking lobby.")
        );

        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Traveling to host: %s"),
        *ConnectString
    );

    // Travel to the host.
    PlayerController->ClientTravel(
        ConnectString,
        TRAVEL_Absolute
    );

    OnJoinSessionComplete.Broadcast(true);
}

void USteamSessionSubsystem::BeginFailedJoinCleanup(
    bool bWasMatchmakingJoin,
    const FString& ErrorMessage)
{
    bPendingJoinCleanup = true;
    bRetryMatchmakingAfterJoinCleanup = bWasMatchmakingJoin;
    PendingJoinCleanupError = ErrorMessage;

    if (!SessionInterface.IsValid())
    {
        FinishFailedJoinCleanup(false);
        return;
    }

    const FName SessionName(TEXT("GameSession"));

    // If there is no registered session, there is nothing to destroy.
    if (!SessionInterface->GetNamedSession(SessionName))
    {
        FinishFailedJoinCleanup(true);
        return;
    }

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("SteamSessionSubsystem: Cleaning up failed join. Matchmaking=%s"),
        bWasMatchmakingJoin ? TEXT("true") : TEXT("false")
    );

    DestroySession();
}

void USteamSessionSubsystem::FinishFailedJoinCleanup(bool bDestroySucceeded)
{
    if (!bPendingJoinCleanup)
    {
        return;
    }

    const bool bWasMatchmakingJoin = bRetryMatchmakingAfterJoinCleanup;
    const FString ErrorMessage = PendingJoinCleanupError;

    // Clear state before triggering any further operations.
    bPendingJoinCleanup = false;
    bRetryMatchmakingAfterJoinCleanup = false;
    PendingJoinCleanupError.Empty();

    if (!bDestroySucceeded)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("SteamSessionSubsystem: Failed to clean up session after join failure.")
        );

        if (bWasMatchmakingJoin)
        {
            OnMatchmakingFailed.Broadcast(
                TEXT("Matchmaking failed because the previous session could not be cleaned up.")
            );
        }
        else
        {
            OnJoinSessionComplete.Broadcast(false);
        }

        return;
    }

    if (bWasMatchmakingJoin)
    {
        HandleMatchmakingJoinFailure(ErrorMessage);
    }
    else
    {
        OnJoinSessionComplete.Broadcast(false);
    }
}
#pragma endregion

#pragma region Steam Friends Invite
void USteamSessionSubsystem::ReadFriendsList()
{
    if (!FriendsInterface.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Friends Interface is invalid!"));

        TArray<FSteamFriendInfo> EmptyFriends;
        OnFriendsListRead.Broadcast(false, EmptyFriends);
        return;
    }

    const FString ListName = EFriendsLists::ToString(EFriendsLists::Default);

    ReadFriendsListCompleteDelegate =
        FOnReadFriendsListComplete::CreateUObject(
            this,
            &USteamSessionSubsystem::HandleReadFriendsListComplete
        );

    const bool bStarted = FriendsInterface->ReadFriendsList(
        0,
        ListName,
        ReadFriendsListCompleteDelegate
    );

    if (!bStarted)
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Failed to start reading friends list!"));

        TArray<FSteamFriendInfo> EmptyFriends;
        OnFriendsListRead.Broadcast(false, EmptyFriends);
    }
}

void USteamSessionSubsystem::HandleReadFriendsListComplete(
    int32 LocalUserNum,
    bool bWasSuccessful,
    const FString& ListName,
    const FString& ErrorStr)
{
    TArray<FSteamFriendInfo> Friends;

    if (bWasSuccessful)
    {
        TArray<TSharedRef<FOnlineFriend>> OnlineFriends;

        if (FriendsInterface->GetFriendsList(LocalUserNum, ListName, OnlineFriends))
        {
            for (const TSharedRef<FOnlineFriend>& OnlineFriend : OnlineFriends)
            {
                FSteamFriendInfo FriendInfo;

                FriendInfo.DisplayName = OnlineFriend->GetDisplayName();
                FriendInfo.UserId = OnlineFriend->GetUserId()->ToString();

                const FOnlineUserPresence& Presence = OnlineFriend->GetPresence();

                FriendInfo.bIsOnline = Presence.bIsOnline;
                FriendInfo.bIsPlayingThisGame = Presence.bIsPlayingThisGame;
                FriendInfo.bIsJoinable = Presence.bIsJoinable;

                Friends.Add(FriendInfo);
            }
        }
        else
        {
            bWasSuccessful = false;
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Friends list read. Success=%s Friends=%d Error=%s"),
        bWasSuccessful ? TEXT("TRUE") : TEXT("FALSE"),
        Friends.Num(),
        *ErrorStr);

    OnFriendsListRead.Broadcast(bWasSuccessful, Friends);
}

bool USteamSessionSubsystem::InviteFriend(const FString& FriendUserId)
{
    if (!SessionInterface.IsValid() || !IdentityInterface.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Required interfaces are invalid."));
        return false;
    }

    const FName SessionName = FName(TEXT("GameSession"));

    if (!SessionInterface->GetNamedSession(SessionName))
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Cannot invite friend. No active session."));
        return false;
    }

    if (FriendUserId.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Invalid friend ID."));
        return false;
    }

    // Convert the Steam ID string back into the platform-specific unique ID.
    FUniqueNetIdPtr FriendId = IdentityInterface->CreateUniquePlayerId(FriendUserId);

    if (!FriendId.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Failed to create friend UniqueNetId."));
        return false;
    }

    const bool bSuccess = SessionInterface->SendSessionInviteToFriend(
        0,
        SessionName,
        *FriendId
    );

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Sending invite to %s. Success=%s"),
        *FriendUserId,
        bSuccess ? TEXT("TRUE") : TEXT("FALSE"));

    return bSuccess;
}

void USteamSessionSubsystem::HandleSessionInviteAccepted(
    const bool bWasSuccessful,
    const int32 ControllerId,
    FUniqueNetIdPtr UserId,
    const FOnlineSessionSearchResult& InviteResult)
{
    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Invite accepted callback. Success=%s"),
        bWasSuccessful ? TEXT("TRUE") : TEXT("FALSE"));

    if (!bWasSuccessful || !InviteResult.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Invalid accepted invitation."));
        OnJoinSessionComplete.Broadcast(false);
        return;
    }

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: Joining session from invitation."));

    bJoiningMatchmaking = false;
    JoinSessionInternal(InviteResult, ControllerId);
}
#pragma endregion

#pragma region Cancel and Return To Menu
void USteamSessionSubsystem::CancelAndReturnToMainMenu(TSoftObjectPtr<UWorld> MainMenuWorld)
{
    if (bCancelingToMainMenu)
    {
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Return to menu is already in progress."));
        return;
    }

    if (MainMenuWorld.IsNull())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Cannot return to menu. Main menu world reference is invalid."));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Canceling current activity and returning to main menu."));

    bCancelingToMainMenu = true;
    PendingMainMenuWorld = MainMenuWorld;

    // Stop any future reconciliation searches.
    StopLobbyReconciliationTimer();

    // Prevent existing cleanup/handoff logic from starting another operation.
    bPendingJoinCleanup = false;
    bRetryMatchmakingAfterJoinCleanup = false;
    PendingJoinCleanupError.Empty();

    bPendingLobbyReconciliationJoin = false;
    PendingReconciliationTarget = FOnlineSessionSearchResult();

    // If a search is active, request cancellation and wait for its completion callback.
    if (FindSessionsCompleteDelegateHandle.IsValid())
    {
        bSearchingForMatchmaking = false;
        bSearchingByRoomCode = false;
        bSearchingForLobbyReconciliation = false;

        UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Canceling active session search."));

        SessionInterface->CancelFindSessions();
        return;
    }

    // An asynchronous operation is already underway. Its callback will continue cleanup.
    if (JoinSessionCompleteDelegateHandle.IsValid() ||
        CreateSessionCompleteDelegateHandle.IsValid() ||
        DestroySessionCompleteDelegateHandle.IsValid())
    {
        return;
    }

    ContinueCancelAndReturnToMainMenu();
}


void USteamSessionSubsystem::ContinueCancelAndReturnToMainMenu()
{
    if (!bCancelingToMainMenu)
    {
        return;
    }

    // Wait for any outstanding asynchronous operation.
    if (FindSessionsCompleteDelegateHandle.IsValid() ||
        JoinSessionCompleteDelegateHandle.IsValid() ||
        CreateSessionCompleteDelegateHandle.IsValid() ||
        DestroySessionCompleteDelegateHandle.IsValid())
    {
        return;
    }

    if (SessionInterface.IsValid() && SessionInterface->GetNamedSession(FName(TEXT("GameSession"))))
    {
        UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Destroying active session before returning to menu."));

        DestroySession();

        // If destruction started successfully, HandleDestroySessionComplete
        // will finish the return-to-menu operation.
        if (DestroySessionCompleteDelegateHandle.IsValid())
        {
            return;
        }

        // DestroySession may fail synchronously, in which case no callback follows.
        UE_LOG(LogTemp, Warning, TEXT("SteamSessionSubsystem: Session destruction did not start. Returning to menu anyway."));

        FinishCancelAndReturnToMainMenu();
        return;
    }

    FinishCancelAndReturnToMainMenu();
}


void USteamSessionSubsystem::FinishCancelAndReturnToMainMenu()
{
    if (!bCancelingToMainMenu)
    {
        return;
    }

    const FString MainMenuPackageName = PendingMainMenuWorld.ToSoftObjectPath().GetLongPackageName();

    if (MainMenuPackageName.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Cannot return to menu. Main menu map reference could not be resolved."));

        bCancelingToMainMenu = false;
        PendingMainMenuWorld.Reset();
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("SteamSessionSubsystem: Opening main menu map: %s"), *MainMenuPackageName);

    // Clear cancellation state before opening the map.
    bCancelingToMainMenu = false;
    PendingMainMenuWorld.Reset();

    UGameplayStatics::OpenLevel(
        GetWorld(),
        FName(*MainMenuPackageName),
        true
    );
}
#pragma endregion

#pragma region Utility
FString USteamSessionSubsystem::GetGameVersion() const
{
    FString Version;

    GConfig->GetString(
        TEXT("/Script/EngineSettings.GeneralProjectSettings"),
        TEXT("ProjectVersion"),
        Version,
        GGameIni
    );

    return Version;
}

FString USteamSessionSubsystem::GetLocalPlayerNickname() const
{
    if (!IdentityInterface.IsValid())
    {
        return FString();
    }

    return IdentityInterface->GetPlayerNickname(0);
}

bool USteamSessionSubsystem::IsSessionVersionCompatible(const FOnlineSessionSearchResult& SearchResult) const
{
    FString SessionVersion;

    if (!SearchResult.Session.SessionSettings.Get(GAME_VERSION_KEY, SessionVersion))
    {
        return false;
    }

    return SessionVersion == GetGameVersion();
}

FString USteamSessionSubsystem::GetHostedRoomCode() const
{
    return HostedRoomCode;
}

bool USteamSessionSubsystem::IsCurrentSessionMatchmaking() const
{
    if (!SessionInterface.IsValid())
    {
        return false;
    }

    const FNamedOnlineSession* NamedSession = SessionInterface->GetNamedSession(FName(TEXT("GameSession")));

    if (!NamedSession)
    {
        return false;
    }

    FString SessionType;

    if (!NamedSession->SessionSettings.Get(FName(TEXT("SESSION_TYPE")), SessionType))
    {
        return false;
    }

    return SessionType == TEXT("Matchmaking");
}
#pragma endregion