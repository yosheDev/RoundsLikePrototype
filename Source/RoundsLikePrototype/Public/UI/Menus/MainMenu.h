// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Subsystems/SteamSessionSubsystem.h"
#include "MainMenu.generated.h"

class UButton;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API UMainMenu : public UUserWidget
{
	GENERATED_BODY()
	
public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Maps")
	TSoftObjectPtr<UWorld> CustomLobbyMap;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Maps")
	TSoftObjectPtr<UWorld> MatchmakingLobbyMap;

	UPROPERTY()
	TObjectPtr<USteamSessionSubsystem> SessionSubsystem;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> FindMatchButton;

	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	TObjectPtr<UButton> HostButton;

	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	TObjectPtr<UButton> JoinButton;

	UPROPERTY(meta = (BindWidget))
	UEditableTextBox* RoomCodeTextBox;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* JoinStatusText;

	UFUNCTION()
	void OnFindMatchButtonClicked();

	UFUNCTION()
	void HandleMatchmakingFailed(const FString& ErrorMessage);

	UFUNCTION(BlueprintCallable)
	void OnHostButtonClicked();

	UFUNCTION()
	void HandleHostSessionComplete(bool bWasSuccessful);

	UFUNCTION(BlueprintCallable)
	void OnJoinButtonClicked();

	UFUNCTION()
	void HandleRoomCodeSearchComplete(ERoomCodeSearchResult Result);

	UFUNCTION()
	void HandleJoinSessionComplete(bool bWasSuccessful);

private:
	
	bool bPendingMatchmakingHost = false;
};
