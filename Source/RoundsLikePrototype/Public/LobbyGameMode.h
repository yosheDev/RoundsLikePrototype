// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Data/ArenaMaps.h"
#include "Subsystems/MatchInstanceSubsystem.h"
#include "LobbyGameMode.generated.h"

class AFPSGameState;
class AFPSPlayerState;
class APlayerController;
class ALobbyPlayerController;
class UWorld;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API AFPSLobbyGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:

    AFPSLobbyGameMode();

    virtual void BeginPlay() override;

    virtual void PostLogin(APlayerController* NewPlayer) override;

    virtual void Logout(AController* Exiting) override;

    void NotifyLoadingAnimationFinished(ALobbyPlayerController* PlayerController, EMatchLoadingScreenPhase FinishedPhase);

    void RequestStartMatch(AController* RequestingController);

protected:

    // Maps available for the initial match arena. Eventually make this and he only in FPSGameMode pull from same place so I only have to populate one.
    UPROPERTY(EditDefaultsOnly, Category = "Lobby | Maps")
    TObjectPtr<UArenaMapsDataAsset> ArenaMapData;

    UPROPERTY()
    TObjectPtr<AFPSGameState> FPSGameState;

    // This ONLY EXISTS here so the map actually cooks. For some reason it was NOT cooking.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Maps")
    TArray<TSoftObjectPtr<UWorld>> MapsToCook;

private:

    // Prevents multiple players joining at nearly the same time from triggering multiple travels.
    bool bTravelStarted = false;

    // Assigns a joining player to an available match slot.
    void RegisterPlayer(AFPSPlayerState* PlayerState);

    // Removes a departing player from their match slot.
    void UnregisterPlayer(AFPSPlayerState* PlayerState);

    // Called once both player slots have been filled.
    void TryStartMatch();

    // Selects a random arena and travels there.
    void TravelToFirstArena();

    /** Keeps track of which player controllers are ready to progress with the match. */
    UPROPERTY()
    TSet<TObjectPtr<ALobbyPlayerController>> ReadyPlayers;
};
