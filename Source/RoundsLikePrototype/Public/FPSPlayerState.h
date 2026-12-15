// Copyrighted Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Components/FPSAbilitySystemComponent.h"
#include "Abilities/AttributeSets/VitalityAttributeSet.h"
#include "Abilities/AttributeSets/MovementAttributeSet.h"
#include "Abilities/AttributeSets/GunplayAttributeSet.h"
#include "GameplayTagContainer.h"
#include "Abilities/AbilityDefinition.h"
#include "Engine/DataTable.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "FPSPlayerState.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAllocationSucceeded, int32);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnSenseStateChanged,
	bool, bIsActive,
	float, CooldownAlpha
);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnSlideStateChanged,
	bool, bIsActive,
	float, CooldownAlpha
);

UCLASS()
class ROUNDSLIKEPROTOTYPE_API AFPSPlayerState : public APlayerState
{
	GENERATED_BODY()
	
public:
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Player")
	FString PlayerDisplayName;

	void SetPlayerDisplayName(const FString& NewName);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Abilities)
	TObjectPtr<UFPSAbilitySystemComponent> FPSAbilitySystemComponent;

	UPROPERTY(Replicated)
	TArray<FGameplayTag> AccruedAbilities;

	/*   Do this when you need the definition from the AccruedAbility

	UAbilityDefinition* Definition = AbilityDefinitions::Find(AccruedAbilities[i].AbilityTag); (or instead of tag use the ID)

	*/

	// Returns FGameplayTagContainer of all granted abilities.
	UFUNCTION()
	FGameplayTagContainer GetOwnedAbilityTags();


	UPROPERTY()
	TObjectPtr<UVitalityAttributeSet> VitalityAttributeSet;

	UPROPERTY()
	TObjectPtr<UMovementAttributeSet> MovementAttributeSet;

	UPROPERTY()
	TObjectPtr<UGunplayAttributeSet> GunplayAttributeSet;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attributes")
	TObjectPtr<UDataTable> VitalityAttributeDataTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attributes")
	TObjectPtr<UDataTable> MovementAttributeDataTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attributes")
	TObjectPtr<UDataTable> GunplayAttributeDataTable;

protected:
	UPROPERTY()
	TMap<FString, float> SavedVitalityAttributesMap;

	UPROPERTY()
	TMap<FString, float> SavedMovementAttributesMap;

	UPROPERTY()
	TMap<FString, float> SavedGunplayAttributesMap;

public:
	AFPSPlayerState();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const;

	virtual void CopyProperties(APlayerState* PlayerState) override;

	// Call this to restore player abilities and attributes.
	void RestorePlayerBuildsAfterTravel();

	// Sets AttributeMaps to have values that were saved from previous travel session.
	void RestoreSavedAttributesAfterTravel();

	// Reapplied abilities after travel session.
	void ReapplyAbilitiesAfterTravel();

	// Makes proper calls after async functions have executed to sync the player character data with restored build data.
	void SyncCharacterData();

	void ApplyAbilityDefinition(UAbilityDefinition* Definition);

	virtual void PostInitializeComponents() override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Server, Reliable)
	void Server_AddAccruedAbility(FGameplayTag AbilityTag);

	UFUNCTION(Server, Reliable)
	void Server_RequestAllocateBottlecaps(uint8 Amount, int32 WidgetID, const TArray<FBottlecapReturnLocation>& AllocationLocations);

	UFUNCTION(Server, Reliable)
	void Server_RequestDeallocateBottlecaps(int32 WidgetID);

	UFUNCTION(Client, Reliable)
	void Client_AllocationSucceeded(int32 WidgetID);

	UFUNCTION(Client, Reliable)
	void Client_AllocationFailed(int32 WidgetID);

	FOnAllocationSucceeded OnAllocationSucceeded;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay();

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason);

#pragma region Sensing
public:
	UPROPERTY(BlueprintAssignable, Category = "Abilities|Sense")
	FOnSenseStateChanged OnSenseStateChanged;

	void SetSenseActive(bool bActive);

	void SetSenseCooldownAlpha(float NewAlpha);

	UFUNCTION(BlueprintPure, Category = "Abilities|Sense")
	bool IsSenseActive() const { return bSenseActive; }

	UFUNCTION(BlueprintPure, Category = "Abilities|Sense")
	float GetSenseCooldownAlpha() const { return SenseCooldownAlpha; }

private:

	void HandleSenseCooldownTagChanged(const FGameplayTag Tag, int32 NewCount);

	void UpdateSenseCooldownAlpha();
	
	FTimerHandle SenseCooldownTimerHandle;

	FDelegateHandle SenseCooldownTagChangedHandle;

	bool bSenseActive = false;

	float SenseCooldownAlpha = 0.0f;
#pragma endregion

#pragma region Sliding
public:
	UPROPERTY(BlueprintAssignable, Category = "Abilities|Sense")
	FOnSlideStateChanged OnSlideStateChanged;

	void SetSlideActive(bool bActive);

	void SetSlideCooldownAlpha(float NewAlpha);

	UFUNCTION(BlueprintPure, Category = "Abilities|Sense")
	bool IsSlideActive() const { return bSlideActive; }

	UFUNCTION(BlueprintPure, Category = "Abilities|Sense")
	float GetSlideCooldownAlpha() const { return SlideCooldownAlpha; }

private:

	void HandleSlideCooldownTagChanged(const FGameplayTag Tag, int32 NewCount);

	void UpdateSlideCooldownAlpha();


	FTimerHandle SlideCooldownTimerHandle;

	FDelegateHandle SlideCooldownTagChangedHandle;

	bool bSlideActive = false;

	float SlideCooldownAlpha = 0.0f;
#pragma endregion
};
