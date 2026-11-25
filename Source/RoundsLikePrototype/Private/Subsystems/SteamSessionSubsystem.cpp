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

void USteamSessionSubsystem::HostSession(int32 NumPublicConnections)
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

void USteamSessionSubsystem::HandleFindSessionsComplete(bool bWasSuccessful)
{
    SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(
        FindSessionsCompleteDelegateHandle
    );

    FindSessionsCompleteDelegateHandle.Reset();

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

            SessionInfo.MaxPlayers =
                SearchResult.Session.SessionSettings.NumPublicConnections;

            SessionInfo.OpenPublicConnections =
                SearchResult.Session.NumOpenPublicConnections;

            SessionInfo.CurrentPlayers =
                SessionInfo.MaxPlayers - SessionInfo.OpenPublicConnections;

            SessionInfo.PingInMs = SearchResult.PingInMs;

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

