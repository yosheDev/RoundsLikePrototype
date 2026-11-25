// Copyright Jacob Jones 2026


#include "UI/Menus/SteamFriendEntryWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "UI/Menus/SteamFriendsWidget.h"

void USteamFriendEntryWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (InviteButton)
    {
        InviteButton->OnClicked.AddDynamic(
            this,
            &USteamFriendEntryWidget::HandleInviteButtonClicked
        );
    }
}

void USteamFriendEntryWidget::InitializeFriendEntry(
    const FSteamFriendInfo& InFriendInfo,
    USteamFriendsWidget* InParentWidget)
{
    FriendInfo = InFriendInfo;
    ParentWidget = InParentWidget;

    UpdateDisplay();
}

void USteamFriendEntryWidget::UpdateDisplay()
{
    if (FriendNameText)
    {
        FriendNameText->SetText(
            FText::FromString(FriendInfo.DisplayName)
        );
    }

    if (FriendStatusText)
    {
        FString Status;

        if (FriendInfo.bIsPlayingThisGame)
        {
            Status = TEXT("Playing this game");
        }
        else if (FriendInfo.bIsOnline)
        {
            Status = TEXT("Online");
        }
        else
        {
            Status = TEXT("Offline");
        }

        FriendStatusText->SetText(FText::FromString(Status));
    }
}

void USteamFriendEntryWidget::HandleInviteButtonClicked()
{
    if (ParentWidget)
    {
        ParentWidget->InviteFriend(FriendInfo);
    }
}