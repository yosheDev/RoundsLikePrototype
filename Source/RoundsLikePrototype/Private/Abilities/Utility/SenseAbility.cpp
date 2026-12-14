// Copyright Jacob Jones 2026


#include "Abilities/Utility/SenseAbility.h"
#include "FPSCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"
#include "FPSPlayerState.h"

UE_DEFINE_GAMEPLAY_TAG(TAG_Sense, "GameplayAbility.Utility.Sense");
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Sense, "GameplayAbility.Utility.Sense.Cooldown");

USenseAbility::USenseAbility()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

    ActivationOwnedTags.AddTag(TAG_Sense);
    ActivationBlockedTags.AddTag(TAG_Sense);

    SenseCooldownTags.AddTag(TAG_Cooldown_Sense);
}

const FGameplayTagContainer* USenseAbility::GetCooldownTags() const
{
    return &SenseCooldownTags;
}

void USenseAbility::ActivateAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(
        Handle,
        ActorInfo,
        ActivationInfo,
        TriggerEventData
    );

    if (!CommitAbilityCost(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    BeginSenseEffect();
}

void USenseAbility::BeginSenseEffect()
{
    UWorld* World = GetWorld();

    if (!World)
    {
        EndAbility(
            CurrentSpecHandle,
            CurrentActorInfo,
            CurrentActivationInfo,
            true,
            true
        );

        return;
    }

    SenseStartTime = World->GetTimeSeconds();

    const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();

    bRunLocalVisuals = ActorInfo && ActorInfo->IsLocallyControlled();

    if (bRunLocalVisuals)
    {
        LocalCharacter = Cast<AFPSCharacter>(GetAvatarActorFromActorInfo());

        if (LocalCharacter.IsValid())
        {
            LocalPlayerState = Cast<AFPSPlayerState>(LocalCharacter->GetPlayerState());

            if (LocalPlayerState.IsValid())
            {
                LocalPlayerState->SetSenseActive(true);
            }

            // Start with the reveal completely invisible.
            LocalCharacter->UpdateSensePostProcessWeight(0.0f);

            TArray<AActor*> FoundCharacters;

            UGameplayStatics::GetAllActorsOfClass(
                World,
                AFPSCharacter::StaticClass(),
                FoundCharacters
            );

            for (AActor* FoundActor : FoundCharacters)
            {
                AFPSCharacter* TargetCharacter = Cast<AFPSCharacter>(FoundActor);

                if (!IsValid(TargetCharacter) || TargetCharacter == LocalCharacter.Get())
                {
                    continue;
                }

                TargetCharacter->SetSenseHighlightEnabled(true);

                HighlightedCharacters.Add(TargetCharacter);
            }
        }
    }

    // Both server and owning client track the ability duration.
    World->GetTimerManager().SetTimer(
        SenseUpdateTimerHandle,
        this,
        &USenseAbility::UpdateSenseEffect,
        0.02f,
        true
    );
}

void USenseAbility::UpdateSenseEffect()
{
    UWorld* World = GetWorld();

    if (!World)
    {
        EndAbility(
            CurrentSpecHandle,
            CurrentActorInfo,
            CurrentActivationInfo,
            true,
            false
        );

        return;
    }

    const float ElapsedTime = World->GetTimeSeconds() - SenseStartTime;

    const float FadeInEnd = FadeInDuration;
    const float RevealEnd = FadeInDuration + RevealDuration;
    const float EffectEnd = FadeInDuration + RevealDuration + FadeOutDuration;

    float RevealAlpha = 0.0f;

    if (ElapsedTime < FadeInEnd && FadeInDuration > 0.0f)
    {
        // Fade in.
        RevealAlpha = ElapsedTime / FadeInDuration;
    }
    else if (ElapsedTime < RevealEnd)
    {
        // Fully revealed.
        RevealAlpha = 1.0f;
    }
    else if (ElapsedTime < EffectEnd && FadeOutDuration > 0.0f)
    {
        // Fade out.
        const float FadeOutElapsed = ElapsedTime - RevealEnd;

        RevealAlpha = 1.0f - (FadeOutElapsed / FadeOutDuration);
    }
    else
    {
        if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
        {
            // The server starts the cooldown after the Sense effect finishes.
            ApplyCooldown(
                CurrentSpecHandle,
                CurrentActorInfo,
                CurrentActivationInfo
            );

            EndAbility(
                CurrentSpecHandle,
                CurrentActorInfo,
                CurrentActivationInfo,
                true,
                false
            );
        }
        else
        {
            // The owning client finishes its local visuals.
            CleanupSenseEffect();
        }

        return;
    }

    if (bRunLocalVisuals && LocalCharacter.IsValid())
    {
        LocalCharacter->UpdateSensePostProcessWeight(RevealAlpha);
    }
}

void USenseAbility::CleanupSenseEffect()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(SenseUpdateTimerHandle);
    }

    if (bRunLocalVisuals)
    {
        if (LocalCharacter.IsValid())
        {
            LocalCharacter->UpdateSensePostProcessWeight(0.0f);
        }

        if (LocalPlayerState.IsValid())
        {
            LocalPlayerState->SetSenseCooldownAlpha(1.0f);
            LocalPlayerState->SetSenseActive(false);
        }

        for (TWeakObjectPtr<AFPSCharacter>& Target : HighlightedCharacters)
        {
            if (Target.IsValid())
            {
                Target->SetSenseHighlightEnabled(false);
            }
        }
    }

    HighlightedCharacters.Empty();
    LocalCharacter.Reset();
    LocalPlayerState.Reset();
    bRunLocalVisuals = false;
}

void USenseAbility::EndAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    bool bReplicateEndAbility,
    bool bWasCancelled)
{
    CleanupSenseEffect();

    Super::EndAbility(
        Handle,
        ActorInfo,
        ActivationInfo,
        bReplicateEndAbility,
        bWasCancelled
    );
}