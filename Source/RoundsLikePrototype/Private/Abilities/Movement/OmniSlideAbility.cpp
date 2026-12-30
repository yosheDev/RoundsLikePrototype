// Copyright Jacob Jones 2026


#include "Abilities/Movement/OmniSlideAbility.h"
#include "Engine/World.h"
#include "FPSCharacter.h"
#include "Components/FPSCharacterMovementComponent.h"
#include "FPSPlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG(TAG_Slide, "GameplayAbility.Utility.Slide");
UE_DEFINE_GAMEPLAY_TAG(TAG_Cooldown_Slide, "GameplayAbility.Utility.Slide.Cooldown");

UOmniSlideAbility::UOmniSlideAbility()
{
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

    ActivationOwnedTags.AddTag(TAG_Slide);
    ActivationBlockedTags.AddTag(TAG_Slide);

    SlideCooldownTags.AddTag(TAG_Cooldown_Slide);
}

const FGameplayTagContainer* UOmniSlideAbility::GetCooldownTags() const
{
    return &SlideCooldownTags;
}

void UOmniSlideAbility::ActivateAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
    UE_LOG(LogTemp, Log, TEXT("SlideLog: Ability activated."));

    AFPSCharacter* Character = Cast<AFPSCharacter>(CurrentActorInfo->AvatarActor.Get());

    if (Character->GetCharacterMovement()->IsFalling() || Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement())->IsSliding())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    // Commit cost only so that cooldown doesn't start yet, only start cooldown after the slide ends.
    if (!CommitAbilityCost(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    ExecuteOmniSlide();

    if (!bSlideStarted)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    SlideStartTime = GetWorld()->GetTimeSeconds();

    GetWorld()->GetTimerManager().SetTimer(
        SlideUpdateTimerHandle,
        this,
        &UOmniSlideAbility::UpdateSlideEffect,
        0.02f,
        true
    );
}

void UOmniSlideAbility::EndAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    bool bReplicateEndAbility,
    bool bWasCancelled)
{
    if (bSlideStarted && !bCooldownApplied)
    {
        bCooldownApplied = true;

        const bool bCooldownCommitted = CommitAbilityCooldown(
            Handle,
            ActorInfo,
            ActivationInfo,
            true
        );

        UE_LOG(
            LogTemp,
            Warning,
            TEXT("SlideLog: Cooldown committed: %s"),
            bCooldownCommitted ? TEXT("TRUE") : TEXT("FALSE")
        );
    }

    if (LocalPlayerState.IsValid())
    {
        LocalPlayerState->SetSlideActive(false);
        LocalPlayerState->SetSlideCooldownAlpha(1.0f);
    }

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(SlideUpdateTimerHandle);
    }

    bSlideStarted = false;

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

    if (bCooldownApplied)
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimer(
                SlideUpdateTimerHandle,
                this,
                &UOmniSlideAbility::UpdateCooldownUI,
                0.02f,
                true
            );
        }
    }
}

void UOmniSlideAbility::ExecuteOmniSlide_Implementation()
{
    // Overridden in Blueprint
    UE_LOG(LogTemp, Log, TEXT("SlideLog: ExecuteOmniSlide"));
    AFPSCharacter* Character = Cast<AFPSCharacter>(CurrentActorInfo->AvatarActor.Get());

    if (!Character)
    {
        return;
    }
    
    bSlideStarted = true;
    bCooldownApplied = false;

    Character->RequestSlide();

    LocalPlayerState = Cast<AFPSPlayerState>(Character->GetPlayerState());

    if (LocalPlayerState.IsValid())
    {
        LocalPlayerState->SetSlideActive(true);
        LocalPlayerState->SetSlideCooldownAlpha(0.0f);
    }

    if (SlideSound)
    {
        UGameplayStatics::SpawnSoundAttached(
            SlideSound,
            Character->GetRootComponent(),
            NAME_None,
            FVector::ZeroVector,
            FRotator::ZeroRotator,
            EAttachLocation::KeepRelativeOffset,
            true,
            1.0f,
            1.0f,
            0.0f,
            SlideSoundAttenuation,
            nullptr,
            true

        );
    }
}

void UOmniSlideAbility::UpdateSlideEffect()
{
    UWorld* World = GetWorld();

    if (!World)
    {
        return;
    }

    AFPSCharacter* Character = Cast<AFPSCharacter>(CurrentActorInfo->AvatarActor.Get());

    if (!Character)
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
        return;
    }

    const float ElapsedTime = World->GetTimeSeconds() - SlideStartTime;

    if (ElapsedTime >= Cast<UFPSCharacterMovementComponent>(Character->GetCharacterMovement())->SlideDuration)
    {
        EndAbility(
            CurrentSpecHandle,
            CurrentActorInfo,
            CurrentActivationInfo,
            true,
            false
        );
    }
}

void UOmniSlideAbility::UpdateCooldownUI()
{
    if (!LocalPlayerState.IsValid())
    {
        return;
    }

    float TimeRemaining = 0.0f;
    float CooldownDuration = 0.0f;

    GetCooldownTimeRemainingAndDuration(
        CurrentSpecHandle,
        CurrentActorInfo,
        TimeRemaining,
        CooldownDuration
    );

    const float CooldownAlpha = CooldownDuration > 0.0f ? FMath::Clamp(TimeRemaining / CooldownDuration, 0.0f, 1.0f) : 0.0f;

    LocalPlayerState->SetSlideCooldownAlpha(CooldownAlpha);

    if (TimeRemaining <= 0.0f)
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(SlideUpdateTimerHandle);
        }
    }
}