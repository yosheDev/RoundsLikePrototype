// Copyrighted Jacob Jones 2026

#pragma once

// Preprocessor Directives
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FPSHudController.h"
#include "EnhancedInputSubsystems.h"
#include "FPSGameState.h"
#include "Sound/SoundBase.h"
#include "FPSPlayerController.generated.h"

// Forward Declarations
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
class AFPSCharacter;


UCLASS(abstract, config = "Game")
class ROUNDSLIKEPROTOTYPE_API AFPSPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintReadOnly, Category = "Player")
	AFPSCharacter* PlayerCharacter;

	virtual void PreClientTravel(const FString& PendingURL, ETravelType TravelType, bool bIsSeamlessTravel) override;

	virtual void OnRep_PlayerState() override;

protected:

	#pragma region Input Actions
	/** Default input mapping contexts for players */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultInputMappingContexts;

	#pragma region Input Actions
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* PrimaryFireAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* ShiftAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* SenseAction;
	#pragma endregion

	/** Set up input action bindings */
	virtual void SetupInputComponent() override;

	virtual void SetupMappingContexts();

	#pragma endregion

	UPROPERTY(EditAnywhere, Category = "Player")
	FName PlayerPawnTag = FName("Player");
	
public:

	#pragma region Input Public

	UFUNCTION(BlueprintCallable)
	void SetInputEnabled(bool bIsEnabled);

	UFUNCTION(BlueprintCallable, Client, Reliable)
	void Client_SetInputEnabled(bool bIsEnabled);

	#pragma endregion

	#pragma region UI Display

	UFUNCTION(BlueprintCallable, Client, Reliable)
	void Client_ShowDraftScreen();

	UFUNCTION(BlueprintCallable, Client, Reliable)
	void Client_SetCanSelectUI(bool CanSelectUI);

	UFUNCTION(BlueprintCallable)
	void SetDisplayHUD(bool bCanDisplay);

	UFUNCTION(Server, Reliable)
	void Server_SetHoveredStat(int32 WidgetID);

	UFUNCTION(BlueprintCallable, Client, Reliable)
	void Client_ResetPresentationRoundWinsDisplay();

	UFUNCTION(BlueprintCallable, Client, Reliable)
	void Client_PresentMatchState(FGamePlayerData PlayerOneData, FGamePlayerData PlayerTwoData, uint8 CurrentLoserID, bool IsFullPoint = false);

	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_NotifyMatchStateDisplayComplete();

	#pragma endregion

	#pragma region Match State

	UFUNCTION(BlueprintCallable, Client, Reliable)
	void Client_ForceDraftEnd(bool ApplySelected = true);

	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_NotifyRoundEndComplete();

	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_FinishedDraft();

	UFUNCTION(BlueprintCallable, Client, Reliable)
	void Client_OnMatchPhaseChanged(EMatchPhase NewPhase);

	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_NotifyLoadingAnimationFinished(EMatchLoadingScreenPhase FinishedPhase);

	UFUNCTION(Client, Reliable)
	void ClientReturnToMainMenu();

	#pragma endregion

	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_PlayHurtFX();

	UFUNCTION(Client, Reliable)
	void Client_PlaySoundEffect(USoundBase* Sound, bool bIs2D = true);

	UFUNCTION(Server, Reliable)
	void Server_SetSteamDisplayName(const FString& SteamDisplayName);

	void SubmitSteamDisplayName();

	UFUNCTION(Server, Reliable)
	void Server_SaveSteamDisplayNameSnapshot();

protected:
	#pragma region Input Functions
	virtual void MoveInput(const FInputActionValue& Value);
	virtual void LookInput(const FInputActionValue& Value);

	virtual void JumpInputStarted(const FInputActionValue& Value);
	virtual void JumpInputCompleted(const FInputActionValue& Value);

	virtual void PrimaryFireInputStarted(const FInputActionValue& Value);
	virtual void PrimaryFireInputTriggered(const FInputActionValue& Value);
	virtual void PrimaryFireInputCompleted(const FInputActionValue& Value);

	virtual void ShiftInputStarted(const FInputActionValue& Value);
	virtual void ShiftInputCompleted(const FInputActionValue& Value);

	virtual void SenseInputStarted(const FInputActionValue& Value);
	#pragma endregion

	/** Gameplay Initialization */
	virtual void BeginPlay() override;

	/** Pawn Initialization */
	virtual void OnPossess(APawn* InPawn) override;

	/** Called if the possessed pawn is destroyed */
	UFUNCTION()
	void OnPawnDestroyed(AActor* DestroyedActor);
};
