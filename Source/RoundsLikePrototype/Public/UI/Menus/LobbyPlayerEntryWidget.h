// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyPlayerEntryWidget.generated.h"

class APlayerState;
class UTextBlock;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API ULobbyPlayerEntryWidget : public UUserWidget
{
    GENERATED_BODY()

public:

    void InitializePlayerEntry(APlayerState* InPlayerState);

protected:

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> PlayerNameText;

private:

    UPROPERTY()
    TObjectPtr<APlayerState> PlayerState;
};
