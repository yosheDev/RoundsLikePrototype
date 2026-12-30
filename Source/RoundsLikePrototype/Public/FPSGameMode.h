// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FPSPlayerController.h"
#include "FPSGameState.h"
#include "Data/ArenaMaps.h"
#include "Enums/SpawnSide.h"
#include "Curves/CurveFloat.h"
#include "FPSGameMode.generated.h"

class AFPSPlayerStart;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API AFPSGameMode : public AGameModeBase
{
	GENERATED_BODY()
	
public:

	// Amount of round wins needed to win the match.
	UPROPERTY(EditDefaultsOnly, Category = "Default | Match")
	uint8 WinsRequired = 2;

	// Amount of wins needed between each drafting phase.
	UPROPERTY(EditDefaultsOnly, Category = "Default | Match")
	uint8 RoundSeriesWinsNeeded = 2;

	UPROPERTY(EditDefaultsOnly, Category = "Default | Maps")
	TObjectPtr<UArenaMapsDataAsset> ArenaMapData;

	UPROPERTY(EditDefaultsOnly, Category = "Draft", meta = (ClampMin = "5.0"))
	float DraftTimeLimit = 30.0f;

	UPROPERTY()
	AFPSGameState* FPSGameState;
	
	/** Tracks that can play for the match. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Music")
	TArray<TSoftObjectPtr<USoundBase>> MusicTracks;

protected:

	/** The timer handle that will be used for any countdowns, delays, etc. for match state transitions and flow. */
	UPROPERTY()
	FTimerHandle MatchTimerHandle;

private:
	/** Stores player starts that have already been assigned a player. This prevents players from ever spawning at the same location. */
	UPROPERTY()
	TArray<TObjectPtr<AFPSPlayerStart>> UsedPlayerStarts;

	/** Randomly assigned after loading an arena. This determines which ESpawnSide PlayerOne and PlayerTwo will choose a PlayerStart from. */
	UPROPERTY()
	bool bPlayerOneIsRed;

	/** Keeps track of which player controllers are ready to progress with the match. */
	UPROPERTY()
	TSet<TObjectPtr<AFPSPlayerController>> ReadyPlayers;

	UPROPERTY()
	FString PendingArenaMapPath;

public:

	virtual void BeginPlay() override;

	virtual void PostLogin(APlayerController* NewPlayer) override;

	virtual void Logout(AController* Exiting) override;

	virtual void InitGameState() override;

	virtual void HandleSeamlessTravelPlayer(AController*& C) override;

	void RebindPlayerStates();

	virtual void RestartPlayer(AController* NewPlayer) override;

	/** Used for checking if round start countdown should occur yet. */
	UPROPERTY()
	TSet<TObjectPtr<AController>> SpawnedPlayers;

protected:

	/** Determines which FPSPlayerStart a controller should use. Executes as part of Super::RestartPlayer(). */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	/** Gets the Spawn Side that the player should spawn at for the current arena. */
	ESpawnSide GetSpawnSide(AController* Player);

	/** Determins the next arena to load and initiates the loading transition sequence on all clients. */
	void PrepareLoadNextArena();

	/** Actually begin the travel sequence to the pending arena. */
	void LoadNextArena();

	/** Callback once ServerTravel() has completely finished. */
	virtual void PostSeamlessTravel() override;

	/** Used for checking if round start countdown should occur yet. True by default for editor testing (being able to load in straight away.) */
	bool bHasFinishedTravel = true;
	
	// Keeps track of whether or not the transition outro has already been called to play.
	bool bHasStartedLoadingOutro = false;
public:

	/** Only succeeds if EMatchPhase is IsStarting, all players have spawned, and seamless travel has completed. */
	void TryRoundStart();

	/** State machine execution call for changing the match phase. */
	void SetMatchPhase(EMatchPhase NewPhase);

	void GivePoint(uint8 PlayerID);

	/** Starts the draft phase for abilities. Only loser of previous round picks unless it is the first round, in which both players choose 1 ability. */
	void StartDraft();

	/** Generate the ability pool to choose from. Each player has a seperate pool to pick from. */
	void GenerateAbilityChoices();

	/** When the draft timer runs out before player has submitted their choices. */
	void HandleDraftTimeExpired();

	/** Executes when the loser player has locked in their draft pick. */
	void PlayerFinishedDraft(AFPSPlayerController* PC);

	/** Handles actual closing of the draft phase. */
	void FinishDraft();

	/** Executes after ability draft stage has completed. Counts down the start for the round. */
	void BeginRoundStartCountdown();

	/** Starts the next round. Loads arena, spawns players, starts game. */
	void StartRound();

	/** Executes when a player dies. First player to die is the loser. */
	void OnPlayerDefeated(APlayerController* Loser);

	/** Clients call this once they have completed round end animations/procedures. Ensures client and server are both ready for the draft phase, even on low latency. */
	UFUNCTION()
	void NotifyRoundEndComplete(AFPSPlayerController* PlayerController);

	UFUNCTION()
	void NotifyMatchStateDisplayComplete(AFPSPlayerController* PlayerController);

	UFUNCTION()
	void NotifyLoadingAnimationFinished(AFPSPlayerController* PlayerController, EMatchLoadingScreenPhase FinishedPhase);

	/** The match has ended. */
	UFUNCTION(BlueprintCallable)
	void EndMatch();

	void ReturnToLobby();
	void ReturnToMainMenu();

	UFUNCTION()
	void HandleSessionDestroyed(bool bWasSuccessful);

private:

	bool bMatchEnding = false;

	/** Clears the HashSet being used to store which players are ready to progress. */
	void ResetReadyPlayers();

	/** Destroys all player pawns. */
	void DestroyPawns();

	void SetPlayersControlEnabled(bool bEnabled);

#pragma region Presentation
protected:
	// Plays after a round has ended and displays player scores. Afterwards, either loads into draft or matchend.
	void PresentMatchState(bool IsFullPoint);
#pragma endregion

#pragma region Ability Loading Gate
private:

	bool bWaitingForAbilityDefinitions = false;
	bool bHasStartedDraft = false;

	void HandleAbilityDefinitionsReady();
	void BeginDraftNow();
#pragma endregion
};
