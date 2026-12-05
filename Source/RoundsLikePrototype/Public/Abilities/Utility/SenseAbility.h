// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "SenseAbility.generated.h"

class AFPSCharacter;
class UGameplayEffect;
class AFPSPlayerState;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API USenseAbility : public UGameplayAbility
{
	GENERATED_BODY()
	
public:

    USenseAbility();

protected:

    virtual const FGameplayTagContainer* GetCooldownTags() const override;

private:

    FGameplayTagContainer SenseCooldownTags;
    TWeakObjectPtr<AFPSPlayerState> LocalPlayerState;

protected:

    // Total time the reveal remains active.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sense")
    float RevealDuration = 3.0f;

    // Time taken to fade the silhouette in.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sense")
    float FadeInDuration = 0.5f;

    // Time taken to fade the silhouette out.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sense")
    float FadeOutDuration = 1.0f;

    // Cooldown effect applied when the ability activates.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sense")
    TSubclassOf<UGameplayEffect> CooldownEffect;

public:

    virtual void ActivateAbility(
        const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo,
        const FGameplayEventData* TriggerEventData
    ) override;

    virtual void EndAbility(
        const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo,
        bool bReplicateEndAbility,
        bool bWasCancelled
    ) override;

private:

    void BeginSenseEffect();
    void UpdateSenseEffect();
    void CleanupSenseEffect();

    TArray<TWeakObjectPtr<AFPSCharacter>> HighlightedCharacters;

    TWeakObjectPtr<AFPSCharacter> LocalCharacter;

    FTimerHandle SenseUpdateTimerHandle;

    float SenseStartTime = 0.0f;

    bool bRunLocalVisuals = false;
};
