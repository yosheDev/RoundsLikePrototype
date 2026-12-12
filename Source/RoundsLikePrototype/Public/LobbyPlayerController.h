// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Subsystems/MatchInstanceSubsystem.h"
#include "UI/Menus/LobbyMainWidget.h"
#include "LobbyPlayerController.generated.h"

/**
 * 
 */
UCLASS()
class ROUNDSLIKEPROTOTYPE_API ALobbyPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	virtual void BeginPlay() override;

	UFUNCTION(Server, Reliable)
	void Server_SetPlayerDisplayName(const FString& DisplayName);

	// Screen-loading animation finished.
	UFUNCTION(BlueprintCallable, Server, Reliable)
	void Server_NotifyLoadingAnimationFinished(EMatchLoadingScreenPhase FinishedPhase);

	UFUNCTION(Server, Reliable)
	void ServerRequestStartMatch();

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<ULobbyMainWidget> LobbyWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> MatchmakingLobbyWidgetClass;

	UPROPERTY()
	TObjectPtr<ULobbyMainWidget> LobbyWidget;

	UPROPERTY()
	TObjectPtr<UUserWidget> MatchmakingLobbyWidget;
};
