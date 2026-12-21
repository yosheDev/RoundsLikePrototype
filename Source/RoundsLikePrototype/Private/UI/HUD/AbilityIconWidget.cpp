// Copyright Jacob Jones 2026


#include "UI/HUD/AbilityIconWidget.h"

void UAbilityIconWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (Icon && IconMaterial)
	{
		Icon->SetBrushFromMaterial(IconMaterial);
		DynamicMaterialInstance = Icon->GetDynamicMaterial();
		if (DynamicMaterialInstance)
		{
			DynamicMaterialInstance->SetScalarParameterValue(FName("Active"), bAbilityActive ? 1.0f : 0.0f);
			DynamicMaterialInstance->SetScalarParameterValue(FName("CooldownAlpha"), CooldownAlpha);
		}
	}
}

void UAbilityIconWidget::SetAbilityActive_Implementation(bool bActive)
{
	if (DynamicMaterialInstance)
	{
		bAbilityActive = bActive;
		DynamicMaterialInstance->SetScalarParameterValue(FName("Active"), bAbilityActive ? 1.0f : 0.0f);
	}
}

void UAbilityIconWidget::SetCooldownAlpha_Implementation(float NewAlpha)
{
	if (DynamicMaterialInstance)
	{
		CooldownAlpha = FMath::Clamp(NewAlpha, 0.0f, 1.0f);
		if (DynamicMaterialInstance)
		{
			DynamicMaterialInstance->SetScalarParameterValue(FName("CooldownAlpha"), CooldownAlpha);
		}
	}
}