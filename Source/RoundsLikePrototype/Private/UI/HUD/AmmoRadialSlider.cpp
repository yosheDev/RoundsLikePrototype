// Copyright Jacob Jones 2026


#include "UI/HUD/AmmoRadialSlider.h"
#include "Components/RadialSlider.h"
#include "Components/Image.h"

void UAmmoRadialSlider::NativeConstruct()
{
	Super::NativeConstruct();

	if (AmmoRingImage)
	{
		if (UMaterialInterface* BaseMaterial = Cast<UMaterialInterface>(AmmoRingImage->GetBrush().GetResourceObject()))
		{
			AmmoRingMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			AmmoRingImage->SetBrushFromMaterial(AmmoRingMaterial);
		}
	}
}

void UAmmoRadialSlider::UpdateAmmoSlider(int32 CurrentAmmo, int32 MaxAmmo, float AmmoRegenRemainingTime, float AmmoRegenDuration)
{
	#pragma region Previous Slider Logic
	//float AmmoSectionLength = 1.0f / MaxAmmo;

	//UE_LOG(LogTemp, Log, TEXT("CurrentAmmo: [%f]"), static_cast<float>(CurrentAmmo));
	//UE_LOG(LogTemp, Log, TEXT("MaxAmmo: [%f]"), static_cast<float>(MaxAmmo));
	//// This will be current ammo slider value + Ammo Section Length * Regen Time (0-1)
	//// 
	//// Update Current Ammo bar. CurrentAmmo / MaxAmmo.
	//CurrentAmmoSlider->SetValue(static_cast<float>(CurrentAmmo) / static_cast<float>(MaxAmmo));
	//UE_LOG(LogTemp, Log, TEXT("CurrentAmmoSlider: [%f]"), CurrentAmmoSlider->Value);
	//UE_LOG(LogTemp, Log, TEXT("AmmoRegenRemainingTime: [%f]"), static_cast<float>(AmmoRegenRemainingTime));
	//// This will be current ammo slider value + Ammo Section Length * Regen Time (0-1)
	//AmmoRegenSlider->SetValue(CurrentAmmoSlider->Value + ( (1.0f - (AmmoRegenRemainingTime / AmmoRegenDuration)) * AmmoSectionLength));
    #pragma endregion

    if (!AmmoRingMaterial || MaxAmmo <= 0) { return; }

    const float AmmoFill = FMath::Clamp(static_cast<float>(CurrentAmmo) / MaxAmmo, 0.0f, 1.0f);
    const float RegenProgress = AmmoRegenDuration > 0.0f ? FMath::Clamp(1.0f - (AmmoRegenRemainingTime / AmmoRegenDuration), 0.0f, 1.0f) : 0.0f;

	UE_LOG(LogTemp, Warning,
		TEXT("Ammo Material Update | Current: %d | Max: %d | Regen Remaining: %.3f | Regen Duration: %.3f | Regen Progress: %.3f"),
		CurrentAmmo,
		MaxAmmo,
		AmmoRegenRemainingTime,
		AmmoRegenDuration,
		RegenProgress
	);

    AmmoRingMaterial->SetScalarParameterValue(TEXT("CurrentAmmo"), CurrentAmmo);
    AmmoRingMaterial->SetScalarParameterValue(TEXT("RegenProgress"), RegenProgress);
    AmmoRingMaterial->SetScalarParameterValue(TEXT("MaxAmmo"), static_cast<float>(MaxAmmo));
}