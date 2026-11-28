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

    // Configure session settings.
    FOnlineSessionSettings SessionSettings;

    SessionSettings.bIsLANMatch = false;
    SessionSettings.NumPublicConnections = NumPublicConnections;
    SessionSettings.NumPrivateConnections = 0;

    SessionSettings.bShouldAdvertise = true;
    SessionSettings.bAllowJoinInProgress = true;
    SessionSettings.bAllowInvites = true;

    SessionSettings.bUsesPresence = true;
    SessionSettings.bUseLobbiesIfAvailable = true;

    SessionSettings.bAllowJoinViaPresence = true;
    SessionSettings.bAllowJoinViaPresenceFriendsOnly = true;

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

        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: CreateSession request failed to start!"));

        OnHostSessionComplete.Broadcast(false);
    }
}

void USteamSessionSubsystem::DestroySession()
{
    if (!SessionInterface.IsValid())
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: Cannot destroy session. Session Interface is invalid."));

        OnDestroySessionComplete.Broadcast(false);
        return;
    }

    const FName SessionName = FName(TEXT("GameSession"));

    if (!SessionInterface->GetNamedSession(SessionName))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SteamSessionSubsystem: No active session to destroy."));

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

        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: DestroySession request failed to start."));

        OnDestroySessionComplete.Broadcast(false);
    }
}

void USteamSessionSubsystem::HandleDestroySessionComplete(
    FName SessionName,
    bool bWasSuccessful)
{
    SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(
        DestroySessionCompleteDelegateHandle
    );

    DestroySessionCompleteDelegateHandle.Reset();

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: DestroySessionComplete. Session=%s Success=%s"),
        *SessionName.ToString(),
        bWasSuccessful ? TEXT("TRUE") : TEXT("FALSE")
    );

    if (bWasSuccessful)
    {
        HostedRoomCode.Empty();
    }

    OnDestroySessionComplete.Broadcast(bWasSuccessful);
}

void USteamSessionSubsystem::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
    SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteDelegateHandle);

    CreateSessionCompleteDelegateHandle.Reset();

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: CreateSessionComplete. Session=%s Success=%s"),
        *SessionName.ToString(),
        bWasSuccessful ? TEXT("TRUE") : TEXT("FALSE")
    );

    OnHostSessionComplete.Broadcast(bWasSuccessful);
}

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
    SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
        FindSessionsCompleteDelegateHandle
    );

    FindSessionsCompleteDelegateHandle.Reset();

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

        JoinSessionInternal(
            MatchingSessions[0],
            0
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

    JoinSessionInternal(SessionSearch->SearchResults[SessionIndex], 0);
}

void USteamSessionSubsystem::JoinSessionInternal(
    const FOnlineSessionSearchResult& SearchResult,
    int32 LocalUserNum)
{
    if (!SessionInterface.IsValid() || !SearchResult.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: Invalid session interface or search result."));
        OnJoinSessionComplete.Broadcast(false);
        return;
    }

    if (!IsSessionVersionCompatible(SearchResult))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SteamSessionSubsystem: Cannot join session. Version mismatch. Local=%s"),
            *GetGameVersion()
        );

        OnJoinSessionComplete.Broadcast(false);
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
        SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(
            JoinSessionCompleteDelegateHandle
        );

        JoinSessionCompleteDelegateHandle.Reset();

        UE_LOG(LogTemp, Error, TEXT("SteamSessionSubsystem: JoinSession request failed to start!"));

        OnJoinSessionComplete.Broadcast(false);
    }
}

void USteamSessionSubsystem::HandleJoinSessionComplete(
    FName SessionName,
    EOnJoinSessionCompleteResult::Type Result)
{
    SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(
        JoinSessionCompleteDelegateHandle
    );

    JoinSessionCompleteDelegateHandle.Reset();

    const bool bWasSuccessful =
        Result == EOnJoinSessionCompleteResult::Success;

    UE_LOG(LogTemp, Log,
        TEXT("SteamSessionSubsystem: JoinSessionComplete. Success=%s Result=%d"),
        bWasSuccessful ? TEXT("TRUE") : TEXT("FALSE"),
        static_cast<int32>(Result)
    );

    if (!bWasSuccessful)
    {
        OnJoinSessionComplete.Broadcast(false);
        return;
    }

    // Get the connection address.
    FString ConnectString;

    if (!SessionInterface->GetResolvedConnectString(
        SessionName,
        ConnectString))
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: Failed to resolve connection string!"));

        OnJoinSessionComplete.Broadcast(false);
        return;
    }

    // Find the local player controller.
    UWorld* World = GetWorld();

    APlayerController* PlayerController =
        World ? World->GetFirstPlayerController() : nullptr;

    if (!PlayerController)
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamSessionSubsystem: Could not find PlayerController!"));

        OnJoinSessionComplete.Broadcast(false);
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

    JoinSessionInternal(InviteResult, ControllerId);
}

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