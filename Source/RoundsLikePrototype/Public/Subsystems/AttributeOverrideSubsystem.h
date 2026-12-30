// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AttributeOverrideSubsystem.generated.h"

class UAbilitySystemComponent;
class UDataTable;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API UAttributeOverrideSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable)
	void SetOverride(FGameplayAttribute Attribute, float Value) { Overrides.Add(Attribute, Value); }

	UFUNCTION(BlueprintCallable)
	void ClearOverride(FGameplayAttribute Attribute) { Overrides.Remove(Attribute); }

	UFUNCTION(BlueprintCallable)
	void ClearAllOverrides() { Overrides.Empty(); }

	UFUNCTION(BlueprintCallable)
	float GetDisplayValue(FGameplayAttribute Attribute, const UDataTable* DefaultsTable) const;

	UFUNCTION(BlueprintPure)
	static FString GetAttributeDisplayName(FGameplayAttribute Attribute) { return Attribute.GetName(); }

	void ApplyOverrides(UAbilitySystemComponent* AbilitySystem) const;

private:
	UPROPERTY()
	TMap<FGameplayAttribute, float> Overrides;
};
