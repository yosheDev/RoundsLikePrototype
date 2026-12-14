// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AbilityIconWidget.generated.h"

// Forward declarations
class UImage;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API UAbilityIconWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Ability")
    void SetAbilityActive(bool bActive);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Ability")
    void SetCooldownAlpha(float NewAlpha);

    UPROPERTY(VisibleAnywhere, Category = "UI", meta = (BindWidget))
    TObjectPtr<UImage> Icon;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Material")
    TObjectPtr<UMaterialInterface> IconMaterial;

protected:

    virtual void NativeConstruct() override;

    UPROPERTY(BlueprintReadOnly, Category = "Ability")
    bool bAbilityActive = false;

    UPROPERTY(BlueprintReadOnly, Category = "Ability")
    float CooldownAlpha = 0.0f;

private:
    UPROPERTY(VisibleAnywhere, Transient)
    TObjectPtr<UMaterialInstanceDynamic> DynamicMaterialInstance;
};
