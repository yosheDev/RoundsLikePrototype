// Copyright Jacob Jones 2026


#include "UI/Menus/SteamFriendsWidget.h"

#include "UI/Menus/SteamFriendEntryWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

#include "Engine/GameInstance.h"

void USteamFriendsWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (UGameInstance* GameInstance = GetGameInstance())
    {
        SteamSessionSubsystem =
            GameInstance->GetSubsystem<USteamSessionSubsystem>();
    }

    if (!SteamSessionSubsystem)
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamFriendsWidget: Failed to get SteamSessionSubsystem."));
        return;
    }

    SteamSessionSubsystem->OnFriendsListRead.AddDynamic(
        this,
        &USteamFriendsWidget::HandleFriendsListRead
    );

    if (RefreshButton)
    {
        RefreshButton->OnClicked.AddDynamic(
            this,
            &USteamFriendsWidget::HandleRefreshButtonClicked
        );
    }

    RefreshFriendsList();
}

void USteamFriendsWidget::NativeDestruct()
{
    if (SteamSessionSubsystem)
    {
        SteamSessionSubsystem->OnFriendsListRead.RemoveDynamic(
            this,
            &USteamFriendsWidget::HandleFriendsListRead
        );
    }

    Super::NativeDestruct();
}

void USteamFriendsWidget::RefreshFriendsList()
{
    if (!SteamSessionSubsystem)
    {
        UpdateStatusText(
            FText::FromString(TEXT("Steam is unavailable."))
        );
        return;
    }

    UpdateStatusText(
        FText::FromString(TEXT("Loading friends..."))
    );

    SteamSessionSubsystem->ReadFriendsList();
}

void USteamFriendsWidget::HandleFriendsListRead(
    bool bWasSuccessful,
    const TArray<FSteamFriendInfo>& Friends)
{
    if (!bWasSuccessful)
    {
        UpdateStatusText(
            FText::FromString(TEXT("Failed to retrieve friends list."))
        );

        return;
    }

    PopulateFriendsList(Friends);

    if (Friends.IsEmpty())
    {
        UpdateStatusText(
            FText::FromString(TEXT("No friends found."))
        );
    }
    else
    {
        UpdateStatusText(FText::GetEmpty());
    }
}

void USteamFriendsWidget::PopulateFriendsList(const TArray<FSteamFriendInfo>& Friends)
{
    if (!FriendsContainer)
    {
        UE_LOG(LogTemp, Error, TEXT("SteamFriendsWidget: FriendsContainer is missing."));
        return;
    }

    FriendsContainer->ClearChildren();

    if (!FriendEntryWidgetClass)
    {
        UE_LOG(LogTemp, Error,
            TEXT("SteamFriendsWidget: FriendEntryWidgetClass is not assigned."));
        return;
    }

    for (const FSteamFriendInfo& FriendInfo : Friends)
    {
        USteamFriendEntryWidget* EntryWidget =
            CreateWidget<USteamFriendEntryWidget>(
                GetOwningPlayer(),
                FriendEntryWidgetClass
            );

        if (!EntryWidget)
        {
            continue;
        }

        EntryWidget->InitializeFriendEntry(FriendInfo, this);

        FriendsContainer->AddChild(EntryWidget);
    }
}

void USteamFriendsWidget::InviteFriend(
    const FSteamFriendInfo& FriendInfo)
{
    if (!SteamSessionSubsystem)
    {
        return;
    }

    const bool bSuccess =
        SteamSessionSubsystem->InviteFriend(FriendInfo.UserId);

    if (bSuccess)
    {
        UE_LOG(LogTemp, Log,
            TEXT("SteamFriendsWidget: Invitation request sent to %s."),
            *FriendInfo.DisplayName);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("SteamFriendsWidget: Failed to send invitation to %s."),
            *FriendInfo.DisplayName);
    }
}

void USteamFriendsWidget::HandleRefreshButtonClicked()
{
    RefreshFriendsList();
}

void USteamFriendsWidget::UpdateStatusText(const FText& Text)
{
    if (FriendsStatusText)
    {
        FriendsStatusText->SetText(Text);
    }
}