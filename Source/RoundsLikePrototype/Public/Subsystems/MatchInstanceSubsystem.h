// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LoadingProcessInterface.h"
#include "MatchInstanceSubsystem.generated.h"

class AFPSPlayerState;

UENUM(BlueprintType)
enum class EMatchSessionType : uint8
{
	Hosted,       // Player-hosted game; return to lobby
	Matchmaking   // Matchmade game; return to main menu
};

UENUM(BlueprintType)
enum class EMatchLoadingScreenType : uint8
{
	None,
	ArenaTravel,
	Connecting,
	ReturningToMenu
};

UENUM(BlueprintType)
enum class EMatchLoadingScreenPhase : uint8
{
	None,
	Intro,
	Loading,
	Outro
};

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	WaitingForPlayers,
	AbilityDraft,
	RoundStarting,
	InRound,
	RoundEnd,
	MatchEnd
};

USTRUCT(BlueprintType)
struct FMatchData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EMatchSessionType MatchSessionType = EMatchSessionType::Matchmaking;

	UPROPERTY(BlueprintReadOnly)
	EMatchPhase MatchPhase = EMatchPhase::RoundStarting;

	UPROPERTY(BlueprintReadOnly)
	uint8 RoundNumber = 1;

	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<AFPSPlayerState> PlayerOne = nullptr;

	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<AFPSPlayerState> PlayerTwo = nullptr;

	UPROPERTY(BlueprintReadOnly)
	int32 PlayerOneId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 PlayerTwoId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	FString PlayerOneName = TEXT("Unknown Player");

	UPROPERTY(BlueprintReadOnly)
	FString PlayerTwoName = TEXT("Unknown Player");

	// Number of rounds player one has won.
	UPROPERTY(BlueprintReadOnly)
	uint8 PlayerOneWins = 0;

	// Number of rounds player two has won.
	UPROPERTY(BlueprintReadOnly)
	uint8 PlayerTwoWins = 0;

	// Number of wins player one has in ONLY the current round.
	UPROPERTY(BlueprintReadOnly)
	uint8 PlayerOneRoundWins = 0;

	// Number of wins player two has in ONLY the current round.
	UPROPERTY(BlueprintReadOnly)
	uint8 PlayerTwoRoundWins = 0;

	// Win history of current best of 3 round series.
	UPROPERTY(BlueprintReadOnly)
	TArray<uint8> RoundWinHistory;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnLoadingScreenStateChanged,
	EMatchLoadingScreenType, LoadingType,
	EMatchLoadingScreenPhase, LoadingPhase
);

UCLASS()
class ROUNDSLIKEPROTOTYPE_API UMatchInstanceSubsystem : public UGameInstanceSubsystem, public ILoadingProcessInterface
{
	GENERATED_BODY()
	
	public:
		virtual void Initialize(FSubsystemCollectionBase& Collection) override;
		virtual void Deinitialize() override;

	#pragma region Loading Screen

		// Loading Screen Interface
		virtual bool ShouldShowLoadingScreen(FString& OutReason) const override;

		// Loading Screen Control
		void SetLoadingScreen(EMatchLoadingScreenType NewType, EMatchLoadingScreenPhase NewPhase);

		UFUNCTION(BlueprintPure, Category = "Data")
		EMatchSessionType GetMatchSessionType() const
		{
			return MatchData.MatchSessionType;
		}

		UFUNCTION(BlueprintPure, Category = "Loading Screen")
		EMatchLoadingScreenType GetLoadingScreenType() const
		{
			return LoadingScreenType;
		}

		UFUNCTION(BlueprintPure, Category = "Loading Screen")
		EMatchLoadingScreenPhase GetLoadingScreenPhase() const
		{
			return LoadingScreenPhase;
		}

		UPROPERTY(BlueprintAssignable, Category = "Loading Screen")
		FOnLoadingScreenStateChanged OnLoadingScreenStateChanged;

private:

	UPROPERTY()
	EMatchLoadingScreenType LoadingScreenType = EMatchLoadingScreenType::None;

	UPROPERTY()
	EMatchLoadingScreenPhase LoadingScreenPhase = EMatchLoadingScreenPhase::None;

#pragma endregion

	#pragma region Match Data
	public:
		
		UPROPERTY()
		bool bIsFirstArenaLoad = true;

		UPROPERTY()
		FMatchData MatchData = FMatchData();

		UFUNCTION(BlueprintCallable)
		FMatchData& GetMatchData()
		{
			return MatchData;
		}

		void SetMatchData(FMatchData NewData)
		{
			MatchData = NewData;
		}

		UFUNCTION(BlueprintCallable)
		void SetMatchSessionType(EMatchSessionType SessionType)
		{
			MatchData.MatchSessionType = SessionType;
		}

		void InitializeMatchData()
		{
			FMatchData NewMatchData = FMatchData();
			MatchData = NewMatchData;
		}
	#pragma endregion
};
