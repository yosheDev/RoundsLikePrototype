// Copyright Jacob Jones 2026


#include "UI/Menus/MainMenu.h"
#include "Kismet/GameplayStatics.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Subsystems/SteamSessionSubsystem.h"

void UMainMenu::NativeConstruct()
{
    Super::NativeConstruct();

    UE_LOG(LogTemp, Warning, TEXT("MainMenu: NativeConstruct"));
    UE_LOG(LogTemp, Warning, TEXT("MainMenu: HostButton valid: %s"), IsValid(HostButton) ? TEXT("true") : TEXT("false"));
    UE_LOG(LogTemp, Warning, TEXT("MainMenu: JoinButton valid: %s"), IsValid(JoinButton) ? TEXT("true") : TEXT("false"));

    SessionSubsystem = GetGameInstance()->GetSubsystem<USteamSessionSubsystem>();

    if (IsValid(SessionSubsystem))
    {
        SessionSubsystem->OnHostSessionComplete.AddUniqueDynamic(
            this,
            &UMainMenu::HandleHostSessionComplete
        );

        SessionSubsystem->OnRoomCodeSearchComplete.AddUniqueDynamic(
            this,
            &UMainMenu::HandleRoomCodeSearchComplete
        );

        SessionSubsystem->OnJoinSessionComplete.AddUniqueDynamic(
            this,
            &UMainMenu::HandleJoinSessionComplete
        );
    }

    if (HostButton)
    {
        UE_LOG(LogTemp, Warning, TEXT("MainMenu: Binding HostButton."));
        HostButton->OnClicked.AddUniqueDynamic(
            this,
            &UMainMenu::OnHostButtonClicked
        );
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("MainMenu: HostButton is NULL!"));
    }

    if (JoinButton)
    {
        UE_LOG(LogTemp, Warning, TEXT("MainMenu: Binding JoinButton."));

        JoinButton->OnClicked.AddUniqueDynamic(
            this,
            &UMainMenu::OnJoinButtonClicked
        );
    }

    if (JoinStatusText)
    {
        JoinStatusText->SetText(FText::GetEmpty());
    }
}

void UMainMenu::NativeDestruct()
{
    if (IsValid(SessionSubsystem))
    {
        SessionSubsystem->OnHostSessionComplete.RemoveDynamic(
            this,
            &UMainMenu::HandleHostSessionComplete
        );

        SessionSubsystem->OnRoomCodeSearchComplete.RemoveDynamic(
            this,
            &UMainMenu::HandleRoomCodeSearchComplete
        );

        SessionSubsystem->OnJoinSessionComplete.RemoveDynamic(
            this,
            &UMainMenu::HandleJoinSessionComplete
        );
    }

    Super::NativeDestruct();
}

void UMainMenu::OnHostButtonClicked()
{
    UE_LOG(LogTemp, Warning, TEXT("MainMenu: OnHostButtonClicked FIRED!"));
    if (IsValid(SessionSubsystem))
    {
        UE_LOG(LogTemp, Warning, TEXT("MainMenu: Calling HostSession."));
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

    if (!CustomLobbyMap.IsNull())
    {
        UGameplayStatics::OpenLevel(
            this,
            FName(*CustomLobbyMap.GetLongPackageName()),
            true,
            TEXT("listen")
        );
    }
}

void UMainMenu::OnJoinButtonClicked()
{
    UE_LOG(LogTemp, Warning, TEXT("MainMenu: OnJoinButtonClicked fired!"));

    if (!IsValid(SessionSubsystem))
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSession: Failed to retrieve SteamSessionSubsystem."));

        if (JoinStatusText)
        {
            JoinStatusText->SetText(FText::FromString(TEXT("Connection system unavailable.")));
        }

        return;
    }

    if (!RoomCodeTextBox)
    {
        UE_LOG(LogTemp, Error, TEXT("SteamSession: RoomCodeTextBox is missing."));
        return;
    }

    const FString RoomCode = RoomCodeTextBox->GetText().ToString();

    if (RoomCode.IsEmpty())
    {
        if (JoinStatusText)
        {
            JoinStatusText->SetText(FText::FromString(TEXT("Enter a room code.")));
        }

        return;
    }

    if (JoinStatusText)
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Searching for room...")));
    }

    SessionSubsystem->FindSessionByRoomCode(RoomCode);
}

void UMainMenu::HandleRoomCodeSearchComplete(ERoomCodeSearchResult Result)
{
    if (!JoinStatusText)
    {
        return;
    }

    switch (Result)
    {
    case ERoomCodeSearchResult::SearchFailed:
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Search failed. Try again.")));
        break;
    }

    case ERoomCodeSearchResult::RoomNotFound:
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Room not found. Check the code.")));
        break;
    }

    case ERoomCodeSearchResult::MultipleRoomsFound:
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Multiple rooms found. Try again.")));
        break;
    }

    case ERoomCodeSearchResult::RoomFound:
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Room found. Joining...")));
        break;
    }

    default:
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Unknown search result.")));
        break;
    }
    }
}

void UMainMenu::HandleJoinSessionComplete(bool bWasSuccessful)
{
    if (!JoinStatusText)
    {
        return;
    }

    if (bWasSuccessful)
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Joining game...")));
    }
    else
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Failed to join room. Try again.")));
    }
}