// Copyright Jacob Jones 2026


#include "LobbyPlayerController.h"
#include "UI/Menus/LobbyMainWidget.h"
#include "LobbyGameMode.h"
#include "Engine/World.h"
#include "Subsystems/MatchInstanceSubsystem.h"

void ALobbyPlayerController::BeginPlay()
{
    Super::BeginPlay();

    if (!IsLocalController() || !LobbyWidgetClass)
    {
        return;
    }

    LobbyWidget = CreateWidget<ULobbyMainWidget>(this, LobbyWidgetClass);

    if (LobbyWidget)
    {
        LobbyWidget->AddToViewport();
    }
}

void ALobbyPlayerController::ServerRequestStartMatch_Implementation()
{
    AFPSLobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<AFPSLobbyGameMode>();

    if (!IsValid(LobbyGameMode))
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: Could not find AFPSLobbyGameMode."));
        return;
    }

    LobbyGameMode->RequestStartMatch(this);
}

void ALobbyPlayerController::Server_NotifyLoadingAnimationFinished_Implementation(EMatchLoadingScreenPhase FinishedPhase)
{
    if (AFPSLobbyGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSLobbyGameMode>())
    {
        GameMode->NotifyLoadingAnimationFinished(this, FinishedPhase);
    }
}