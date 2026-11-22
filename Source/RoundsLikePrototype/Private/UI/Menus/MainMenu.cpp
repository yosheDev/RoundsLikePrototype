// Copyright Jacob Jones 2026


#include "UI/Menus/MainMenu.h"
#include "Kismet/GameplayStatics.h"
#include "Components/Button.h"
#include "Subsystems/SteamSessionSubsystem.h"

void UMainMenu::NativeConstruct()
{
    Super::NativeConstruct();
    
    SessionSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

    if (IsValid(SessionSubsystem))
    {
        SessionSubsystem->OnHostSessionComplete.AddUniqueDynamic(this, &UMainMenu::HandleHostSessionComplete);
    }

    if (HostButton)
    {
        HostButton->OnClicked.AddDynamic(this, &UMainMenu::OnHostButtonClicked);
    }

    if (HostButton)
    {
        JoinButton->OnClicked.AddDynamic(this, &UMainMenu::OnJoinButtonClicked);
    }
}

void UMainMenu::NativeDestruct()
{
    if (IsValid(SessionSubsystem))
    {
        SessionSubsystem->OnHostSessionComplete.RemoveDynamic(this, &UMainMenu::HandleHostSessionComplete);
    }

    Super::NativeDestruct();
}

void UMainMenu::OnHostButtonClicked()
{
    if (IsValid(SessionSubsystem))
    {
        SessionSubsystem->HostSession(2);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSession: Failed to retrieve SteamSessionSubsystem."));
        return;
    }
}

void UMainMenu::HandleHostSessionComplete(bool bWasSuccessful)
{
    if (!bWasSuccessful)
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSession: Failed to create Steam session."));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("SteamSession: Steam session created. Opening lobby."));

    UGameplayStatics::OpenLevel(
        this,
        FName("L_Lobby"),
        true,
        TEXT("listen")
    );
}

void UMainMenu::OnJoinButtonClicked()
{

}