// Copyright Jacob Jones 2026


#include "Subsystems/AttributeOverrideSubsystem.h"
#include "AbilitySystemComponent.h"
#include "Engine/DataTable.h"

float UAttributeOverrideSubsystem::GetDisplayValue(FGameplayAttribute Attribute, const UDataTable* DefaultsTable) const
{
	if (const float* OverrideValue = Overrides.Find(Attribute))
	{
		return *OverrideValue;
	}

	if (!DefaultsTable || !Attribute.IsValid())
	{
		return 0.0f;
	}

	const FString RowName = FString::Printf(TEXT("%s.%s"), *Attribute.GetAttributeSetClass()->GetName(), *Attribute.GetName());
	const FAttributeMetaData* Row = DefaultsTable->FindRow<FAttributeMetaData>(FName(*RowName), TEXT("AttributeOverride"));
	return Row ? Row->BaseValue : 0.0f;
}

void UAttributeOverrideSubsystem::ApplyOverrides(UAbilitySystemComponent* AbilitySystem) const
{
	for (const TPair<FGameplayAttribute, float>& Override : Overrides)
	{
		UE_LOG(LogTemp, Warning, TEXT("OVERRIDE: %s = %f"), *Override.Key.GetName(), Override.Value);

		if (AbilitySystem && AbilitySystem->HasAttributeSetForAttribute(Override.Key))
		{
			AbilitySystem->SetNumericAttributeBase(Override.Key, Override.Value);
		}
	}
}
