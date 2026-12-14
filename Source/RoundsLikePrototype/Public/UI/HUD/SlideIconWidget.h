// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SlideIconWidget.generated.h"

/**
 * 
 */
UCLASS()
class ROUNDSLIKEPROTOTYPE_API USlideIconWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Sense")
    void SetSlideActive(bool bActive);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Sense")
    void SetCooldownAlpha(float NewAlpha);

protected:

    UPROPERTY(BlueprintReadOnly, Category = "Sense")
    bool bSlideActive = false;

    UPROPERTY(BlueprintReadOnly, Category = "Sense")
    float CooldownAlpha = 0.0f;
};
