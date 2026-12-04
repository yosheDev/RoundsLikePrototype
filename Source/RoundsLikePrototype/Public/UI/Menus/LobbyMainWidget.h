// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyMainWidget.generated.h"

class AFPSGameState;
class ULobbyPlayerEntryWidget;
class USteamFriendsWidget;
class UVerticalBox;
class UTextBlock;
class UButton;
class ALobbyPlayerController;
class UWorld;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API ULobbyMainWidget : public UUserWidget
{
    GENERATED_BODY()

protected:

    virtual void NativeOnInitialized() override;
    virtual void NativeDestruct() override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lobby")
    TSubclassOf<ULobbyPlayerEntryWidget> PlayerEntryWidgetClass;

    /** Friends list and invitation panel. */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<USteamFriendsWidget> SteamFriendsWidget;

    /** Container for displaying connected players. */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UVerticalBox> PlayersContainer;

    /** Optional lobby status text. */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> LobbyStatusText;

    /** Displays the lobby room code. */
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> LobbyCodeText;

    /** Controls whether the local player is allowed to see host controls. */
    UPROPERTY(BlueprintReadOnly, Category = "Lobby")
    bool bIsLobbyHost = false;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> StartMatchButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> LeaveButton;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TSoftObjectPtr<UWorld> MainMenuWorld;

    UFUNCTION()
    void HandleStartMatchClicked();

    UFUNCTION()
    void HandleLeaveClicked();

public:

    UFUNCTION(BlueprintPure, Category = "Lobby")
    bool IsLobbyHost() const { return bIsLobbyHost; }

private:

    UPROPERTY()
    TObjectPtr<AFPSGameState> FPSGameState;

    UFUNCTION()
    void HandlePlayerArrayChanged();

    void RebuildPlayerList();
};
