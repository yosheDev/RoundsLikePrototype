// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SenseIconWidget.generated.h"

/**
 * 
 */
UCLASS()
class ROUNDSLIKEPROTOTYPE_API USenseIconWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Sense")
    void SetSenseActive(bool bActive);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Sense")
    void SetCooldownAlpha(float NewAlpha);

protected:

    UPROPERTY(BlueprintReadOnly, Category = "Sense")
    bool bSenseActive = false;

    UPROPERTY(BlueprintReadOnly, Category = "Sense")
    float CooldownAlpha = 0.0f;
};
