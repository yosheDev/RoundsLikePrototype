// Copyright Jacob Jones 2026


#include "UI/HUD/SlideIconWidget.h"

void USlideIconWidget::SetSlideActive_Implementation(bool bActive)
{
    bSlideActive = bActive;
}

void USlideIconWidget::SetCooldownAlpha_Implementation(float NewAlpha)
{
    CooldownAlpha = FMath::Clamp(NewAlpha, 0.0f, 1.0f);
}