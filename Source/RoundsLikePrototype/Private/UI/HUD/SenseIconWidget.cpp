// Copyright Jacob Jones 2026


#include "UI/HUD/SenseIconWidget.h"

void USenseIconWidget::SetSenseActive_Implementation(bool bActive)
{
    bSenseActive = bActive;
}

void USenseIconWidget::SetCooldownAlpha_Implementation(float NewAlpha)
{
    CooldownAlpha = FMath::Clamp(NewAlpha, 0.0f, 1.0f);
}