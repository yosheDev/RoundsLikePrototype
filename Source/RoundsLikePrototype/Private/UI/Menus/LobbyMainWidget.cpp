// Copyright Jacob Jones 2026


#include "UI/Menus/LobbyMainWidget.h"

#include "UI/Menus/SteamFriendsWidget.h"
#include "FPSGameState.h"
#include "UI/Menus/LobbyPlayerEntryWidget.h"
#include "GameFramework/PlayerState.h"
#include "Components/VerticalBox.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Components/Button.h"
#include "LobbyPlayerController.h"
#include "Engine/World.h"

void ULobbyMainWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    APlayerController* PlayerController = GetOwningPlayer();

    if (!PlayerController)
    {
        UE_LOG(LogTemp, Error,
            TEXT("LobbyMainWidget: No owning PlayerController."));
        return;
    }

    bIsLobbyHost = PlayerController->HasAuthority();

    if (StartMatchButton)
    {
        StartMatchButton->SetVisibility(
            bIsLobbyHost
            ? ESlateVisibility::Visible
            : ESlateVisibility::Collapsed
        );

        if (bIsLobbyHost)
        {
            StartMatchButton->OnClicked.AddDynamic(
                this,
                &ULobbyMainWidget::HandleStartMatchClicked
            );
        }
    }

    if (LeaveButton)
    {
        LeaveButton->OnClicked.AddDynamic(this, &ULobbyMainWidget::HandleLeaveClicked);
    }

    if (SteamFriendsWidget)
    {
        SteamFriendsWidget->SetVisibility(
            bIsLobbyHost
            ? ESlateVisibility::Visible
            : ESlateVisibility::Collapsed
        );

        if (bIsLobbyHost)
        {
            SteamFriendsWidget->RefreshFriendsList();
        }
    }

    FPSGameState = GetWorld()->GetGameState<AFPSGameState>();

    if (FPSGameState)
    {
        FPSGameState->OnLobbyPlayerArrayChanged.AddDynamic(
            this,
            &ULobbyMainWidget::HandlePlayerArrayChanged
        );

        // Populate immediately in case players already joined.
        RebuildPlayerList();
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("LobbyMainWidget: Failed to find AFPSGameState."));
    }

    if (LobbyStatusText)
    {
        LobbyStatusText->SetText(
            FText::FromString(TEXT("Waiting for players..."))
        );
    }

    USteamSessionSubsystem* SessionSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

    if (LobbyCodeText)
    {
        LobbyCodeText->SetText(FText::FromString(SessionSubsystem->GetHostedRoomCode()));
    }
}

void ULobbyMainWidget::NativeDestruct()
{
    if (FPSGameState)
    {
        FPSGameState->OnLobbyPlayerArrayChanged.RemoveDynamic(
            this,
            &ULobbyMainWidget::HandlePlayerArrayChanged
        );

        FPSGameState = nullptr;
    }

    Super::NativeDestruct();
}

void ULobbyMainWidget::HandlePlayerArrayChanged()
{
    RebuildPlayerList();

    UE_LOG(LogTemp, Log, TEXT("LobbyLog: Lobby UI refreshing. PlayerOne=%s, PlayerTwo=%s"),
        *GetNameSafe(GetWorld()->GetGameState<AFPSGameState>()->PlayerOne),
        *GetNameSafe(GetWorld()->GetGameState<AFPSGameState>()->PlayerTwo));
}

void ULobbyMainWidget::RebuildPlayerList()
{
    if (!FPSGameState || !PlayersContainer)
    {
        return;
    }

    PlayersContainer->ClearChildren();

    if (!PlayerEntryWidgetClass)
    {
        UE_LOG(LogTemp, Error,
            TEXT("LobbyMainWidget: PlayerEntryWidgetClass is not assigned."));
        return;
    }

    for (APlayerState* Player : FPSGameState->PlayerArray)
    {
        if (!IsValid(Player))
        {
            continue;
        }

        ULobbyPlayerEntryWidget* EntryWidget =
            CreateWidget<ULobbyPlayerEntryWidget>(
                GetOwningPlayer(),
                PlayerEntryWidgetClass
            );

        if (!EntryWidget)
        {
            continue;
        }

        EntryWidget->InitializePlayerEntry(Player);

        PlayersContainer->AddChild(EntryWidget);
    }
}

void ULobbyMainWidget::HandleStartMatchClicked()
{
    ALobbyPlayerController* LobbyController = Cast<ALobbyPlayerController>(GetOwningPlayer());

    if (!IsValid(LobbyController))
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: Could not find LobbyPlayerController."));
        return;
    }

    LobbyController->ServerRequestStartMatch();
}

void ULobbyMainWidget::HandleLeaveClicked()
{
    USteamSessionSubsystem* SteamSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

    if (IsValid(SteamSubsystem))
    {
        SteamSubsystem->CancelAndReturnToMainMenu(MainMenuWorld);
    }
}