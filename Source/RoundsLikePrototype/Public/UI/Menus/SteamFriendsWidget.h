// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/SteamSessionSubsystem.h"
#include "SteamFriendsWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;
class USteamFriendEntryWidget;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API USteamFriendsWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    /** Requests an updated friends list from Steam. */
    UFUNCTION(BlueprintCallable, Category = "Steam|Friends")
    void RefreshFriendsList();

    /** Sends an invitation to the specified friend. */
    UFUNCTION(BlueprintCallable, Category = "Steam|Friends")
    void InviteFriend(const FSteamFriendInfo& FriendInfo);

protected:

    virtual void NativeOnInitialized() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> FriendsContainer;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> RefreshButton;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> FriendsStatusText;

    /** Widget class used to create individual friend entries. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Steam|Friends")
    TSubclassOf<USteamFriendEntryWidget> FriendEntryWidgetClass;

    UFUNCTION()
    void HandleFriendsListRead(
        bool bWasSuccessful,
        const TArray<FSteamFriendInfo>& Friends
    );

    UFUNCTION()
    void HandleRefreshButtonClicked();

    void UpdateStatusText(const FText& Text);

private:

    UPROPERTY()
    TObjectPtr<USteamSessionSubsystem> SteamSessionSubsystem;

    void PopulateFriendsList(const TArray<FSteamFriendInfo>& Friends);
};