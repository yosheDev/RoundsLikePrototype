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
        SessionSubsystem->OnHostSessionComplete.AddUniqueDynamic(this, &UMainMenu::HandleHostSessionComplete);

        SessionSubsystem->OnRoomCodeSearchComplete.AddUniqueDynamic(this, &UMainMenu::HandleRoomCodeSearchComplete);

        SessionSubsystem->OnJoinSessionComplete.AddUniqueDynamic(this, &UMainMenu::HandleJoinSessionComplete);

        SessionSubsystem->OnMatchmakingFailed.AddUniqueDynamic(this, &UMainMenu::HandleMatchmakingFailed);
    }


    if (FindMatchButton)
    {
        UE_LOG(LogTemp, Warning, TEXT("MainMenu: Binding FindMatchButton."));
        FindMatchButton->OnClicked.AddUniqueDynamic(
            this,
            &UMainMenu::OnFindMatchButtonClicked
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

        SessionSubsystem->OnMatchmakingFailed.RemoveDynamic(
            this,
            &UMainMenu::HandleMatchmakingFailed
        );
    }

    if (FindMatchButton)
    {
        FindMatchButton->OnClicked.RemoveDynamic(
            this,
            &UMainMenu::OnFindMatchButtonClicked
        );
    }

    if (HostButton)
    {
        HostButton->OnClicked.RemoveDynamic(
            this,
            &UMainMenu::OnHostButtonClicked
        );
    }

    if (JoinButton)
    {
        JoinButton->OnClicked.RemoveDynamic(
            this,
            &UMainMenu::OnJoinButtonClicked
        );
    }

    Super::NativeDestruct();
}

void UMainMenu::OnFindMatchButtonClicked()
{
    UE_LOG(LogTemp, Warning, TEXT("MainMenu: OnFindMatchButtonClicked fired!"));

    if (!IsValid(SessionSubsystem))
    {
        UE_LOG(LogTemp, Error, TEXT("MainMenu: Session subsystem unavailable."));
        return;
    }

    bPendingMatchmakingHost = true;

    UE_LOG(LogTemp, Log, TEXT("MainMenu: Starting matchmaking."));
    SessionSubsystem->FindMatch();
}

void UMainMenu::HandleMatchmakingFailed(const FString& ErrorMessage)
{
    UE_LOG(LogTemp, Warning, TEXT("MainMenu: Matchmaking failed: %s"), *ErrorMessage);

    bPendingMatchmakingHost = false;

    if (JoinStatusText)
    {
        JoinStatusText->SetText(FText::FromString(TEXT("Matchmaking failed. Please try again.")));
    }
}

void UMainMenu::OnHostButtonClicked()
{
    bPendingMatchmakingHost = false;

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
        bPendingMatchmakingHost = false;
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("SteamSession: Steam session created. Opening lobby."));

    const TSoftObjectPtr<UWorld>& LobbyMap = bPendingMatchmakingHost ? MatchmakingLobbyMap : CustomLobbyMap;

    bPendingMatchmakingHost = false;

    if (LobbyMap.IsNull())
    {
        UE_LOG(LogTemp, Error, TEXT("MainMenu: Selected lobby map is not assigned."));
        return;
    }

    if (!CustomLobbyMap.IsNull())
    {
        UGameplayStatics::OpenLevel(
            this,
            FName(*LobbyMap.GetLongPackageName()),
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