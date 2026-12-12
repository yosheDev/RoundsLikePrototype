// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "OnlineSessionSettings.h"
#include "TimerManager.h"

#include "SteamSessionSubsystem.generated.h"

UENUM(BlueprintType)
enum class ESteamSessionType : uint8
{
    PlayerHosted,
    Matchmaking
};

UENUM(BlueprintType)
enum class ESteamMatchState : uint8
{
    Waiting,
    InProgress
};

USTRUCT(BlueprintType)
struct FSteamSessionInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    ESteamSessionType SessionType = ESteamSessionType::PlayerHosted;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    ESteamMatchState MatchState = ESteamMatchState::Waiting;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    FString RoomCode;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    FString GameVersion;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    int32 SearchResultIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    FString HostName;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    int32 CurrentPlayers = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    int32 MaxPlayers = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    int32 OpenPublicConnections = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Sessions")
    int32 PingInMs = 0;
};

USTRUCT(BlueprintType)
struct FSteamFriendInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Friends")
    FString DisplayName;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Friends")
    FString UserId;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Friends")
    bool bIsOnline = false;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Friends")
    bool bIsPlayingThisGame = false;

    UPROPERTY(BlueprintReadOnly, Category = "Steam|Friends")
    bool bIsJoinable = false;
};

UENUM(BlueprintType)
enum class ERoomCodeSearchResult : uint8
{
    SearchFailed,
    RoomNotFound,
    MultipleRoomsFound,
    RoomFound
};

#pragma region Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnHostSessionComplete,
    bool,
    bWasSuccessful
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnSessionsFound,
    bool, bWasSuccessful,
    const TArray<FSteamSessionInfo>&, Sessions
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnJoinSessionResult,
    bool, bWasSuccessful
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnSteamFriendsListRead,
    bool, bWasSuccessful,
    const TArray<FSteamFriendInfo>&, Friends
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnSteamDestroySessionComplete,
    bool,
    bWasSuccessful
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRoomCodeSearchResult,
    ERoomCodeSearchResult,
    Result
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnMatchmakingFailed,
    const FString&,
    ErrorMessage
);
#pragma endregion

UCLASS()
class ROUNDSLIKEPROTOTYPE_API USteamSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	
public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    #pragma region Hosting
    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void HostSession(int32 NumPublicConnections = 2);

    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnHostSessionComplete OnHostSessionComplete;
    #pragma endregion

    #pragma region Session Search
    // Search for available sessions
    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void FindSessions(int32 MaxSearchResults = 100);

    // Search for available searching by the room code metadata.
    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void FindSessionByRoomCode(const FString& RoomCode);

    // Join a session using its index from the search results
    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void JoinSession(int32 SessionIndex);

    // Search completion
    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnSessionsFound OnSessionsFound;

    // Room code search completion
    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnRoomCodeSearchResult OnRoomCodeSearchComplete;

    // Join completion
    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnJoinSessionResult OnJoinSessionComplete;

    // Search for an available matchmaking lobby. Creates a new matchmaking lobby if none are available.
    UFUNCTION(BlueprintCallable, Category = "Steam|Matchmaking")
    void FindMatch();

    UPROPERTY(BlueprintAssignable, Category = "Steam|Matchmaking")
    FOnMatchmakingFailed OnMatchmakingFailed;
    #pragma endregion

    #pragma region Session Destruction

    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void DestroySession();

    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnSteamDestroySessionComplete OnDestroySessionComplete;

#pragma endregion

    #pragma region Friends
   // Requests the local user's Steam friends list.
    UFUNCTION(BlueprintCallable, Category = "Steam|Friends")
    void ReadFriendsList();

    UPROPERTY(BlueprintAssignable, Category = "Steam|Friends")
    FOnSteamFriendsListRead OnFriendsListRead;

    // Sends a session invitation to a friend using their Steam ID.
    UFUNCTION(BlueprintCallable, Category = "Steam|Friends")
    bool InviteFriend(const FString& FriendUserId);
    #pragma endregion

    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void CancelAndReturnToMainMenu(TSoftObjectPtr<UWorld> MainMenuWorld);

    FString GetGameVersion() const;

    UFUNCTION(BlueprintPure, Category = "Steam|Sessions")
    FString GetHostedRoomCode() const;

private:

    // Steam Interfaces
    IOnlineSessionPtr SessionInterface;
    IOnlineFriendsPtr FriendsInterface;
    IOnlineIdentityPtr IdentityInterface;

    // Session metadata keys
    static const FName SESSION_TYPE_KEY;
    static const FName MATCH_STATE_KEY;
    static const FName ROOM_CODE_KEY;
    static const FName GAME_VERSION_KEY;

    // Hosting

    FOnCreateSessionCompleteDelegate CreateSessionCompleteDelegate;
    FDelegateHandle CreateSessionCompleteDelegateHandle;

    FString GenerateRoomCode() const;
    FString HostedRoomCode;

    void CreateSessionInternal(
        int32 NumPublicConnections,
        ESteamSessionType SessionType,
        const FString& RoomCode
    );

    void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);

    // Session Search

    TSharedPtr<FOnlineSessionSearch> SessionSearch;

    FOnFindSessionsCompleteDelegate FindSessionsCompleteDelegate;
    FDelegateHandle FindSessionsCompleteDelegateHandle;

    void HandleFindSessionsComplete(bool bWasSuccessful);

    int32 PendingHostNumPublicConnections = 2;

    // Matchmaking search state
    bool bSearchingForMatchmaking = false;
    bool bJoiningMatchmaking = false;
    int32 MatchmakingJoinRetryCount = 0;
    static constexpr int32 MaxMatchmakingJoinRetries = 3;

    void StartMatchmakingSearch();
    void HandleMatchmakingJoinFailure(const FString& ErrorMessage);

    // Matchmaking lobby reconciliation
    bool bCreatingMatchmakingSession = false;
    bool bHostingMatchmakingLobby = false;
    bool bSearchingForLobbyReconciliation = false;

    FTimerHandle LobbyReconciliationTimerHandle;

    static constexpr float LobbyReconciliationInterval = 12.0f;

    void StartLobbyReconciliationTimer();
    void StopLobbyReconciliationTimer();

    void CheckForOtherMatchmakingLobbies();
    void HandleLobbyReconciliationSearchComplete(bool bWasSuccessful);

    bool bPendingLobbyReconciliationJoin = false;
    FOnlineSessionSearchResult PendingReconciliationTarget;
    void BeginLobbyReconciliationHandoff(const FOnlineSessionSearchResult& TargetSession);
    void FinishLobbyReconciliationHandoff(bool bDestroySucceeded);

    // Room code search
    FString RequestedRoomCode;

    bool bSearchingByRoomCode = false;

    // Session Destruction

    FOnDestroySessionCompleteDelegate DestroySessionCompleteDelegate;
    FDelegateHandle DestroySessionCompleteDelegateHandle;

    void HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful);

    // Joining

    FOnJoinSessionCompleteDelegate JoinSessionCompleteDelegate;
    FDelegateHandle JoinSessionCompleteDelegateHandle;

    void JoinSessionInternal(
        const FOnlineSessionSearchResult& SearchResult,
        int32 LocalUserNum
    );

    void HandleJoinSessionComplete(
        FName SessionName,
        EOnJoinSessionCompleteResult::Type Result
    );

    // Handle Joining matchmaking cleanup if failing after joining session
    bool bPendingJoinCleanup = false;
    bool bRetryMatchmakingAfterJoinCleanup = false;
    FString PendingJoinCleanupError;
    // Records why the join failed and starts destroying the partially joined session.
    void BeginFailedJoinCleanup(bool bWasMatchmakingJoin, const FString& ErrorMessage);

    // Resumes matchmaking if this was a matchmaking join, or reports an ordinary join failure otherwise.
    void FinishFailedJoinCleanup(bool bDestroySucceeded);

    // Friend List

    FOnReadFriendsListComplete ReadFriendsListCompleteDelegate;

    void HandleReadFriendsListComplete(
        int32 LocalUserNum,
        bool bWasSuccessful,
        const FString& ListName,
        const FString& ErrorStr
    );

    // Session Invitations

    FOnSessionUserInviteAcceptedDelegate SessionInviteAcceptedDelegate;
    FDelegateHandle SessionInviteAcceptedDelegateHandle;

    void HandleSessionInviteAccepted(
        const bool bWasSuccessful,
        const int32 ControllerId,
        FUniqueNetIdPtr UserId,
        const FOnlineSessionSearchResult& InviteResult
    );

    bool IsSessionVersionCompatible(const FOnlineSessionSearchResult& SearchResult) const;

    // Return-to-menu cancellation
    bool bCancelingToMainMenu = false;
    TSoftObjectPtr<UWorld> PendingMainMenuWorld;

    void ContinueCancelAndReturnToMainMenu();
    void FinishCancelAndReturnToMainMenu();

public:

    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool IsCurrentSessionMatchmaking() const;

    UFUNCTION(BlueprintCallable, BlueprintPure)
    FString GetLocalPlayerNickname() const;
};
