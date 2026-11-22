// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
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

	UPROPERTY()
	TObjectPtr<USteamSessionSubsystem> SessionSubsystem;

	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	TObjectPtr<UButton> HostButton;

	UPROPERTY(BlueprintReadWrite, meta = (BindWidget))
	TObjectPtr<UButton> JoinButton;

	UFUNCTION(BlueprintCallable)
	void OnHostButtonClicked();

	UFUNCTION()
	void HandleHostSessionComplete(bool bWasSuccessful);

	UFUNCTION(BlueprintCallable)
	void OnJoinButtonClicked();

};
