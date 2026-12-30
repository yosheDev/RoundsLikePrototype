// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Sound/SoundBase.h"
#include "OmniSlideAbility.generated.h"

class AFPSPlayerState;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API UOmniSlideAbility : public UGameplayAbility
{
	GENERATED_BODY()
	
public:

    UOmniSlideAbility();

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Omni Slide|Audio")
    TObjectPtr<USoundBase> SlideSound;

    UPROPERTY(EditDefaultsOnly, Category = "Audio")
    TObjectPtr<USoundAttenuation> SlideSoundAttenuation;

protected:

    virtual const FGameplayTagContainer* GetCooldownTags() const override;

    // Cooldown effect applied when the ability activates.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sense")
    TSubclassOf<UGameplayEffect> CooldownEffect;

private:
    void UpdateSlideEffect();

    FGameplayTagContainer SlideCooldownTags;
    TWeakObjectPtr<AFPSPlayerState> LocalPlayerState;

    FTimerHandle SlideUpdateTimerHandle;
    float SlideStartTime = 0.0f;
    void UpdateCooldownUI();

    bool bSlideStarted = false;
    bool bCooldownApplied = false;

protected:

    virtual void ActivateAbility(
        const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo,
        const FGameplayEventData* TriggerEventData) override;

    virtual void EndAbility(
        const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo,
        bool bReplicateEndAbility,
        bool bWasCancelled) override;

    UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Ability")
    void ExecuteOmniSlide();

    virtual void ExecuteOmniSlide_Implementation();
};
