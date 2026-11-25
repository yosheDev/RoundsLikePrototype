// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "OnlineSessionSettings.h"

#include "SteamSessionSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FSteamSessionInfo
{
    GENERATED_BODY()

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

    // Join a session using its index from the search results
    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void JoinSession(int32 SessionIndex);

    // Search completion
    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnSessionsFound OnSessionsFound;

    // Join completion
    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnJoinSessionResult OnJoinSessionComplete;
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

private:

    // Steam Interfaces
    IOnlineSessionPtr SessionInterface;
    IOnlineFriendsPtr FriendsInterface;
    IOnlineIdentityPtr IdentityInterface;

    // Hosting

    FOnCreateSessionCompleteDelegate CreateSessionCompleteDelegate;
    FDelegateHandle CreateSessionCompleteDelegateHandle;

    void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);

    // Session Search

    TSharedPtr<FOnlineSessionSearch> SessionSearch;

    FOnFindSessionsCompleteDelegate FindSessionsCompleteDelegate;
    FDelegateHandle FindSessionsCompleteDelegateHandle;

    void HandleFindSessionsComplete(bool bWasSuccessful);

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
};
