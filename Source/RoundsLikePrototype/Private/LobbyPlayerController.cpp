// Copyright Jacob Jones 2026


#include "LobbyPlayerController.h"
#include "UI/Menus/LobbyMainWidget.h"
#include "FPSPlayerState.h"
#include "LobbyGameMode.h"
#include "Engine/World.h"
#include "Subsystems/MatchInstanceSubsystem.h"
#include "Subsystems/SteamSessionSubsystem.h"

void ALobbyPlayerController::BeginPlay()
{
    Super::BeginPlay();

    USteamSessionSubsystem* SteamSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

    if (IsValid(SteamSubsystem) && SteamSubsystem->IsCurrentSessionMatchmaking())
    {
        UE_LOG(LogTemp, Error, TEXT("LobbyLog: LobbyPlayerController was unable to find a steam subsession."));
    }

    if (!IsLocalController() || (SteamSubsystem->IsCurrentSessionMatchmaking() ? !MatchmakingLobbyWidgetClass : !LobbyWidgetClass))
    {
        return;
    }

    // Set reference to this players Steam nickname. Eventually this sets the replicated value in PlayerState.
    Server_SetPlayerDisplayName(SteamSubsystem->GetLocalPlayerNickname());

    if (SteamSubsystem->IsCurrentSessionMatchmaking())
    {
        MatchmakingLobbyWidget = CreateWidget<UUserWidget>(this, MatchmakingLobbyWidgetClass);

        if (MatchmakingLobbyWidget)
        {
            MatchmakingLobbyWidget->AddToViewport();
        }
    }
    else
    {
        LobbyWidget = CreateWidget<ULobbyMainWidget>(this, LobbyWidgetClass);

        if (LobbyWidget)
        {
            LobbyWidget->AddToViewport();
        }
    }
    

    
}

void ALobbyPlayerController::Server_SetPlayerDisplayName_Implementation(const FString& DisplayName)
{
    AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();

    if (!IsValid(FPSPlayerState))
    {
        return;
    }

    FPSPlayerState->SetPlayerDisplayName(DisplayName);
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