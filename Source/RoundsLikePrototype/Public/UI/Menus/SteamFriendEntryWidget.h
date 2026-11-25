// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/SteamSessionSubsystem.h"
#include "SteamFriendEntryWidget.generated.h"

class UButton;
class UTextBlock;
class USteamFriendsWidget;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API USteamFriendEntryWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    void InitializeFriendEntry(
        const FSteamFriendInfo& InFriendInfo,
        USteamFriendsWidget* InParentWidget
    );

protected:

    virtual void NativeOnInitialized() override;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> FriendNameText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> FriendStatusText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> InviteButton;

private:

    UPROPERTY()
    FSteamFriendInfo FriendInfo;

    UPROPERTY()
    TObjectPtr<USteamFriendsWidget> ParentWidget;

    UFUNCTION()
    void HandleInviteButtonClicked();

    void UpdateDisplay();
};
