// Copyright Jacob Jones 2026


#include "UI/Menus/LobbyPlayerEntryWidget.h"

#include "GameFramework/PlayerState.h"
#include "Components/TextBlock.h"

void ULobbyPlayerEntryWidget::InitializePlayerEntry(
    APlayerState* InPlayerState)
{
    PlayerState = InPlayerState;

    if (!IsValid(PlayerState))
    {
        return;
    }

    if (PlayerNameText)
    {
        PlayerNameText->SetText(
            FText::FromString(PlayerState->GetPlayerName())
        );
    }
}