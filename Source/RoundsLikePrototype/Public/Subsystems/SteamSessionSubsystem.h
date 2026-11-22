// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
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

UCLASS()
class ROUNDSLIKEPROTOTYPE_API USteamSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	
public:

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Steam|Sessions")
    void HostSession(int32 NumPublicConnections = 2);

    UPROPERTY(BlueprintAssignable, Category = "Steam|Sessions")
    FOnHostSessionComplete OnHostSessionComplete;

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

private:

    // Reference to Steam / Online Subsystem session interface
    IOnlineSessionPtr SessionInterface;

    // Create Session Delegate
    FOnCreateSessionCompleteDelegate CreateSessionCompleteDelegate;
    FDelegateHandle CreateSessionCompleteDelegateHandle;

    // Callback
    void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);

    // Session Search
    TSharedPtr<FOnlineSessionSearch> SessionSearch;

    // Find Sessions Delegate
    FOnFindSessionsCompleteDelegate FindSessionsCompleteDelegate;
    FDelegateHandle FindSessionsCompleteDelegateHandle;

    void HandleFindSessionsComplete(bool bWasSuccessful);

    // Join Session Delegate
    FOnJoinSessionCompleteDelegate JoinSessionCompleteDelegate;
    FDelegateHandle JoinSessionCompleteDelegateHandle;

    void HandleJoinSessionComplete(
        FName SessionName,
        EOnJoinSessionCompleteResult::Type Result
    );
};
