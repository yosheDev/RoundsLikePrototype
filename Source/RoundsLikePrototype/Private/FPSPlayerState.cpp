// Copyrighted Jacob Jones 2026


#include "FPSPlayerState.h"
#include "FPSGameState.h"
#include "FPSCharacter.h"
#include "FPSHudController.h"
#include "Components/FPSAbilitySystemComponent.h"
#include "Engine/DataTable.h"
#include "GameplayEffectTypes.h"
#include "Subsystems/MatchInstanceSubsystem.h"
#include "Subsystems/AttributeOverrideSubsystem.h"
#include "Abilities/AbilityDefinition.h"
#include "Abilities/AbilityDefinitionHelper.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

AFPSPlayerState::AFPSPlayerState()
{
	FPSAbilitySystemComponent = CreateDefaultSubobject<UFPSAbilitySystemComponent>(TEXT("AbilitySystem"));

	VitalityAttributeSet = CreateDefaultSubobject<UVitalityAttributeSet>(TEXT("VitalityAttributeSet"));
	MovementAttributeSet = CreateDefaultSubobject<UMovementAttributeSet>(TEXT("MovementAttributeSet"));
	GunplayAttributeSet = CreateDefaultSubobject<UGunplayAttributeSet>(TEXT("GunplayAttributeSet"));

	FPSAbilitySystemComponent->AddSpawnedAttribute(VitalityAttributeSet);
	FPSAbilitySystemComponent->AddSpawnedAttribute(MovementAttributeSet);
	FPSAbilitySystemComponent->AddSpawnedAttribute(GunplayAttributeSet);

	FPSAbilitySystemComponent->SetIsReplicated(true);
	FPSAbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	/*UE_LOG(LogTemp, Warning,
		TEXT("MYTEST PlayerState ASC: %s"),
		*GetNameSafe(FPSAbilitySystemComponent));

	UE_LOG(LogTemp, Warning,
		TEXT("MYTEST PlayerState Gunplay Set: %s"),
		*GetNameSafe(GunplayAttributeSet));

	UE_LOG(LogTemp, Warning,
		TEXT("MYTEST PlayerState Gunplay Speed: %f"),
		GunplayAttributeSet->GetBulletSpeed());*/
}

void AFPSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AFPSPlayerState, AccruedAbilities);
	DOREPLIFETIME(AFPSPlayerState, PlayerDisplayName);
}

void AFPSPlayerState::SetPlayerDisplayName(const FString& NewName)
{
	PlayerDisplayName = NewName;
}

void AFPSPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);

	AFPSPlayerState* NewPlayerState = Cast<AFPSPlayerState>(PlayerState);
	NewPlayerState->SavedVitalityAttributesMap.Empty();

	#pragma region VitalityAttributeSet
	for (TFieldIterator<FProperty> PropIt(VitalityAttributeSet->GetClass()); PropIt; ++PropIt)
	{
		FProperty* Property = *PropIt;

		if (FGameplayAttribute::IsGameplayAttributeDataProperty(Property))
		{
			if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
			{
				const FGameplayAttributeData* AttributeData =
					StructProp->ContainerPtrToValuePtr<FGameplayAttributeData>(VitalityAttributeSet);

				if (AttributeData)
				{
					const FString AttributeName = Property->GetName();
					const float CurrentValue = AttributeData->GetCurrentValue();

					NewPlayerState->SavedVitalityAttributesMap.Add(
						AttributeName,
						CurrentValue);
				}
			}
		}
	}
	#pragma endregion
	
	#pragma region MovementAttributeSet
	NewPlayerState->SavedMovementAttributesMap.Empty();

	for (TFieldIterator<FProperty> PropIt(MovementAttributeSet->GetClass()); PropIt; ++PropIt)
	{
		FProperty* Property = *PropIt;

		if (FGameplayAttribute::IsGameplayAttributeDataProperty(Property))
		{
			if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
			{
				const FGameplayAttributeData* AttributeData =
					StructProp->ContainerPtrToValuePtr<FGameplayAttributeData>(MovementAttributeSet);

				if (AttributeData)
				{
					const FString AttributeName = Property->GetName();
					const float CurrentValue = AttributeData->GetCurrentValue();

					NewPlayerState->SavedMovementAttributesMap.Add(
						AttributeName,
						CurrentValue);
				}
			}
		}
	}
	#pragma endregion
	
	#pragma region GunplayAttributeSet
	NewPlayerState->SavedGunplayAttributesMap.Empty();

	for (TFieldIterator<FProperty> PropIt(GunplayAttributeSet->GetClass()); PropIt; ++PropIt)
	{
		FProperty* Property = *PropIt;

		if (FGameplayAttribute::IsGameplayAttributeDataProperty(Property))
		{
			if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
			{
				const FGameplayAttributeData* AttributeData =
					StructProp->ContainerPtrToValuePtr<FGameplayAttributeData>(GunplayAttributeSet);

				if (AttributeData)
				{
					const FString AttributeName = Property->GetName();
					const float CurrentValue = AttributeData->GetCurrentValue();

					NewPlayerState->SavedGunplayAttributesMap.Add(
						AttributeName,
						CurrentValue);
				}
			}
		}
	}
	#pragma endregion

	NewPlayerState->AccruedAbilities = AccruedAbilities;

	UE_LOG(LogTemp, Warning,
		TEXT("=== TRAVEL: CopyProperties === MaxSpeed Saved: %f"),
		SavedMovementAttributesMap.FindRef(TEXT("MaxSpeed")));
}

void AFPSPlayerState::RestorePlayerBuildsAfterTravel()
{
	// Required for restoring attributes that use data table to define base amounts. Should exclude anything modified heavily by gameplay affects in it.
	//RestoreSavedAttributesAfterTravel();

	UE_LOG(LogTemp, Warning, TEXT("SERVER RESTORE | Health: %f | MaxHealth: %f"), VitalityAttributeSet->GetHealth(), VitalityAttributeSet->GetMaxHealth());

	ReapplyAbilitiesAfterTravel();

	UE_LOG(LogTemp, Warning, TEXT("SERVER AFTER REAPPLY | Health: %f | MaxHealth: %f"), VitalityAttributeSet->GetHealth(), VitalityAttributeSet->GetMaxHealth());

	SavedVitalityAttributesMap.Empty();
	SavedMovementAttributesMap.Empty();
	SavedGunplayAttributesMap.Empty();
}

void AFPSPlayerState::RestoreSavedAttributesAfterTravel()
{
	if (!(!VitalityAttributeSet || SavedVitalityAttributesMap.Num() == 0))
	{
		/** Loop through the variables on the new VitalityAttributeSet */
		for (TFieldIterator<FProperty> PropIt(VitalityAttributeSet->GetClass()); PropIt; ++PropIt)
		{
			FProperty* Property = *PropIt;

			if (FGameplayAttribute::IsGameplayAttributeDataProperty(Property))
			{
				if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
				{
					FString AttributeName = Property->GetName();

					/** Look up saved value for a specific attribute name */
					if (SavedVitalityAttributesMap.Contains(AttributeName))
					{
						FGameplayAttributeData* AttributeData = StructProp->ContainerPtrToValuePtr<FGameplayAttributeData>(VitalityAttributeSet);
						if (AttributeData)
						{
							// Ignore these transient values, they will just Init to base value (multipliers apply in gameplay effects.)
							if (AttributeName == TEXT("Health"))
							{
								continue;
							}
							if (AttributeName == TEXT("MaxHealth"))
							{
								continue;
							}

							/** Overwrite the default initialization value with the saved value */
							float SavedValue = SavedVitalityAttributesMap[AttributeName];

							AttributeData->SetBaseValue(SavedValue);
							AttributeData->SetCurrentValue(AttributeData->GetBaseValue());
						}
					}
				}
			}
		}
	}

	if (!(!MovementAttributeSet || SavedMovementAttributesMap.Num() == 0))
	{
		/** Loop through the variables on the new MovementAttributeSet */
		for (TFieldIterator<FProperty> PropIt(MovementAttributeSet->GetClass()); PropIt; ++PropIt)
		{
			FProperty* Property = *PropIt;

			if (FGameplayAttribute::IsGameplayAttributeDataProperty(Property))
			{
				if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
				{
					FString AttributeName = Property->GetName();

					/** Look up saved value for a specific attribute name */
					if (SavedMovementAttributesMap.Contains(AttributeName))
					{
						FGameplayAttributeData* AttributeData = StructProp->ContainerPtrToValuePtr<FGameplayAttributeData>(MovementAttributeSet);
						if (AttributeData)
						{
							if (AttributeName == TEXT("MaxSpeed"))
							{
								continue;
							}

							/** Overwrite the default initialization value with the saved value */
							float SavedValue = SavedMovementAttributesMap[AttributeName];

							AttributeData->SetBaseValue(SavedValue);
							AttributeData->SetCurrentValue(AttributeData->GetBaseValue());
						}
					}
				}
			}
		}
	}

	if (!(!GunplayAttributeSet || SavedGunplayAttributesMap.Num() == 0))
	{
		/** Loop through the variables on the new GunplayAttributeSet */
		for (TFieldIterator<FProperty> PropIt(GunplayAttributeSet->GetClass()); PropIt; ++PropIt)
		{
			FProperty* Property = *PropIt;

			if (FGameplayAttribute::IsGameplayAttributeDataProperty(Property))
			{
				if (FStructProperty* StructProp = CastField<FStructProperty>(Property))
				{
					FString AttributeName = Property->GetName();

					/** Look up saved value for a specific attribute name */
					if (SavedGunplayAttributesMap.Contains(AttributeName))
					{
						FGameplayAttributeData* AttributeData = StructProp->ContainerPtrToValuePtr<FGameplayAttributeData>(GunplayAttributeSet);
						if (AttributeData)
						{
							/** Overwrite the default initialization value with the saved value */
							float SavedValue = SavedGunplayAttributesMap[AttributeName];

							AttributeData->SetBaseValue(SavedValue);
							AttributeData->SetCurrentValue(SavedValue);
						}
					}
				}
			}
		}
	}
}

void AFPSPlayerState::ReapplyAbilitiesAfterTravel()
{
	if (!FPSAbilitySystemComponent || AccruedAbilities.Num() == 0)
	{
		return;
	}
	
	// Force a scan of all AbilityDefinitions. Done since this is called immediately after travel, when AssetManager is not guarenteed to have scanned yet.
	AbilityDefinitions::Scan();

	// Get all ability IDs
	TArray<FPrimaryAssetId> AbilityIDs;
	for (const FGameplayTag& AbilityTag : AccruedAbilities)
	{
		if (!AbilityTag.IsValid())
		{
			continue;
		}

		AbilityIDs.Add(FPrimaryAssetId(FPrimaryAssetType(TEXT("AbilityDefinition")),AbilityTag.GetTagName()));
	}
	if (AbilityIDs.Num() == 0){ return; }

	TWeakObjectPtr<AFPSPlayerState> WeakThis(this);

	AbilityDefinitions::Load(
		AbilityIDs,
		[WeakThis](const TArray<UAbilityDefinition*>& Definitions)
		{
			const FGameplayTag WeaponTypeTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Weapon.WeaponType"));

			AFPSPlayerState* PlayerState = WeakThis.Get();

			if (!PlayerState || !PlayerState->FPSAbilitySystemComponent){ return; }

			TArray<UAbilityDefinition*> WeaponTypeDefinitions;	// Must be applied first as they use Override modifiers on Attributes.
			TArray<UAbilityDefinition*> OtherDefinitions;		// Application order is arbitrary.

			for (UAbilityDefinition* Definition : Definitions)
			{
				if (!Definition){ continue; }

				if (Definition->AbilityTag.MatchesTag(WeaponTypeTag))
				{
					WeaponTypeDefinitions.Add(Definition);
				}
				else
				{
					OtherDefinitions.Add(Definition);
				}
			}

			// Weapon type abilities establish the baseline first.
			for (UAbilityDefinition* Definition : WeaponTypeDefinitions)
			{
				PlayerState->ApplyAbilityDefinition(Definition);
			}

			// All other abilities modify the baseline afterward.
			for (UAbilityDefinition* Definition : OtherDefinitions)
			{
				PlayerState->ApplyAbilityDefinition(Definition);
			}

			// Now that everything is loaded, sync all character data.
			PlayerState->SyncCharacterData();
		}
	);
}

void AFPSPlayerState::SyncCharacterData()
{
	// Try to move this into SyncAttributes when I can.

	VitalityAttributeSet->SetHealth(VitalityAttributeSet->GetMaxHealth());

	AFPSCharacter* Character = Cast<AFPSCharacter>(GetPawn());

	if (Character)
	{
		Character->SyncAttributes();
	}
}

void AFPSPlayerState::ApplyAbilityDefinition(UAbilityDefinition* Definition)
{
	#pragma region Grant AbilityTag to player ASC
	// Create blank dynamic effect as vessel to add the tag.
	UGameplayEffect* DynamicEffect = NewObject<UGameplayEffect>(GetTransientPackage(), UGameplayEffect::StaticClass());
	DynamicEffect->DurationPolicy = EGameplayEffectDurationType::Infinite;

	// Tag Component handles granting the tag.
	UTargetTagsGameplayEffectComponent& TargetTagsComponent = DynamicEffect->FindOrAddComponent<UTargetTagsGameplayEffectComponent>();

	// Add the tag.
	FInheritedTagContainer TagContainer;
	TagContainer.AddTag(Definition->AbilityTag);
	TargetTagsComponent.SetAndApplyTargetTagChanges(TagContainer);

	FGameplayEffectContextHandle TagEffectContext = FPSAbilitySystemComponent->MakeEffectContext();
	FActiveGameplayEffectHandle TagActiveHandle = FPSAbilitySystemComponent->ApplyGameplayEffectToSelf(DynamicEffect, 1.0f, TagEffectContext);
	#pragma endregion
	
	// Grant all abilities provided by the Ability Definition.
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : Definition->GASAbilities)
	{
		if (AbilityClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("GRANT: %s ReplicationPolicy=%d"),
				*AbilityClass->GetPathName(),
				static_cast<int32>(AbilityClass.GetDefaultObject()->GetReplicationPolicy()));

			FGameplayAbilitySpec Spec(AbilityClass, 1, -1, this);
			FPSAbilitySystemComponent->GiveAbility(Spec);
		}
	}

	// Apply all effects provided by the Ability Definition.
	for (const TSubclassOf<UGameplayEffect>& EffectClass : Definition->GASEffects)
	{
		UE_LOG(LogTemp, Log, TEXT("TRAVEL - Reapplying effect: [%s]"), *GetNameSafe(EffectClass));

		if (EffectClass)
		{
			FGameplayEffectContextHandle EffectContext = FPSAbilitySystemComponent->MakeEffectContext();

			EffectContext.AddSourceObject(this);

			FGameplayEffectSpecHandle NewSpecHandle = FPSAbilitySystemComponent->MakeOutgoingSpec(EffectClass, 1, EffectContext);

			if (NewSpecHandle.IsValid())
			{
				FPSAbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*NewSpecHandle.Data.Get());

				UE_LOG(LogTemp, Warning,
					TEXT("TRAVEL - Applied Effect: %s | Valid: %d"),
					*GetNameSafe(EffectClass),
					NewSpecHandle.IsValid());
			}
		}
	}
}

void AFPSPlayerState::BeginPlay()
{
	Super::BeginPlay();

	if (!FPSAbilitySystemComponent)
	{
		return;
	}

	const FGameplayTag SenseCooldownTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Utility.Sense.Cooldown"));

	SenseCooldownTagChangedHandle =
		FPSAbilitySystemComponent->RegisterGameplayTagEvent(SenseCooldownTag, EGameplayTagEventType::NewOrRemoved).AddUObject(
			this,
			&AFPSPlayerState::HandleSenseCooldownTagChanged
		);
}

void AFPSPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	if (HasAuthority())
	{
		// Restore Attributes to their Data Table base values. Any upgrades will be reapplied in RestorePlayerBuildsAfterTravel().
		if (VitalityAttributeSet && VitalityAttributeDataTable)
		{
			VitalityAttributeSet->InitFromMetaDataTable(VitalityAttributeDataTable);
		}
		if (MovementAttributeSet && MovementAttributeDataTable)
		{
			MovementAttributeSet->InitFromMetaDataTable(MovementAttributeDataTable);
		}
		if (GunplayAttributeSet && GunplayAttributeDataTable)
		{
			GunplayAttributeSet->InitFromMetaDataTable(GunplayAttributeDataTable);
		}
	}

	// Currently this block also causes issues. Doesn't work as intended yet.
	if (HasAuthority() && GetGameInstance())
	{
		if (const UAttributeOverrideSubsystem* OverrideSubsystem = GetGameInstance()->GetSubsystem<UAttributeOverrideSubsystem>())
		{
			OverrideSubsystem->ApplyOverrides(FPSAbilitySystemComponent);
			VitalityAttributeSet->SetHealth(VitalityAttributeSet->GetMaxHealth());
		}
	}
}

void AFPSPlayerState::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(SenseCooldownTimerHandle);

	if (FPSAbilitySystemComponent && SenseCooldownTagChangedHandle.IsValid())
	{
		const FGameplayTag SenseCooldownTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Utility.Sense.Cooldown"));

		FPSAbilitySystemComponent->RegisterGameplayTagEvent(SenseCooldownTag, EGameplayTagEventType::NewOrRemoved).Remove(SenseCooldownTagChangedHandle);
	}

	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* AFPSPlayerState::GetAbilitySystemComponent() const
{
	return FPSAbilitySystemComponent;
}

void AFPSPlayerState::Server_AddAccruedAbility_Implementation(FGameplayTag AbilityTag)
{
	AccruedAbilities.Add(AbilityTag);
}

FGameplayTagContainer AFPSPlayerState::GetOwnedAbilityTags()
{
	FGameplayTagContainer AllAbilityTags;

	if (FPSAbilitySystemComponent)
	{
		const TArray<FGameplayAbilitySpec>& AbilitySpecs = FPSAbilitySystemComponent->GetActivatableAbilities();

		for (const FGameplayAbilitySpec& Spec : AbilitySpecs)
		{
			if (Spec.Ability)
			{
				AllAbilityTags.AppendTags(Spec.Ability->GetAssetTags());
			}
		}
	}

	return AllAbilityTags;
}

#pragma region Drafting UI Allocation Interfacing
void AFPSPlayerState::Server_RequestAllocateBottlecaps_Implementation(uint8 Amount, int32 WidgetID, const TArray<FBottlecapReturnLocation>& AllocationLocations)
{
	AFPSGameState* GS = GetWorld()->GetGameState<AFPSGameState>();

	if (!GS || !GS->EconomyComponent){ return; }

	// Validate that this player state is the loser.
	if (GS->CurrentLoserState != this)
	{
		return;
	}

	GS->EconomyComponent->RequestAllocateBottlecaps(Amount, WidgetID, AllocationLocations, this);
}

void AFPSPlayerState::Server_RequestDeallocateBottlecaps_Implementation(int32 WidgetID)
{
	AFPSGameState* GS = GetWorld()->GetGameState<AFPSGameState>();

	if (!GS || !GS->EconomyComponent){ return; }

	// Validate that this player state is the loser.
	if (GS->CurrentLoserState != this)
	{
		return;
	}

	GS->EconomyComponent->RequestDeallocateBottlecaps(WidgetID);
}

void AFPSPlayerState::Client_AllocationSucceeded_Implementation(int32 WidgetID)
{
	OnAllocationSucceeded.Broadcast(WidgetID);
}

void AFPSPlayerState::Client_AllocationFailed_Implementation(int32 WidgetID)
{
	//OnAllocationSucceeded.Broadcast(WidgetID);
}
#pragma endregion

#pragma region Sensing
void AFPSPlayerState::SetSenseActive(bool bActive)
{
	if (bSenseActive == bActive)
	{
		return;
	}

	bSenseActive = bActive;

	OnSenseStateChanged.Broadcast(
		bSenseActive,
		SenseCooldownAlpha
	);
}

void AFPSPlayerState::SetSenseCooldownAlpha(float NewAlpha)
{
	NewAlpha = FMath::Clamp(NewAlpha, 0.0f, 1.0f);

	if (FMath::IsNearlyEqual(SenseCooldownAlpha, NewAlpha, 0.001f))
	{
		return;
	}

	SenseCooldownAlpha = NewAlpha;

	OnSenseStateChanged.Broadcast(bSenseActive, SenseCooldownAlpha);
}

void AFPSPlayerState::HandleSenseCooldownTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		// Immediately update when cooldown begins.
		UpdateSenseCooldownAlpha();

		if (!GetWorldTimerManager().IsTimerActive(SenseCooldownTimerHandle))
		{
			GetWorldTimerManager().SetTimer(
				SenseCooldownTimerHandle,
				this,
				&AFPSPlayerState::UpdateSenseCooldownAlpha,
				0.05f,
				true
			);
		}
	}
	else
	{
		// Cooldown has expired.
		GetWorldTimerManager().ClearTimer(SenseCooldownTimerHandle);

		SetSenseCooldownAlpha(0.0f);
	}
}

void AFPSPlayerState::UpdateSenseCooldownAlpha()
{
	if (!FPSAbilitySystemComponent)
	{
		return;
	}

	FGameplayTagContainer CooldownTags;

	CooldownTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Utility.Sense.Cooldown")));

	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags);

	const TArray<TPair<float, float>> ActiveCooldowns = FPSAbilitySystemComponent->GetActiveEffectsTimeRemainingAndDuration(Query);

	if (ActiveCooldowns.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(SenseCooldownTimerHandle);
		SetSenseCooldownAlpha(0.0f);
		return;
	}

	float NewAlpha = 0.0f;

	for (const TPair<float, float>& Cooldown : ActiveCooldowns)
	{
		const float Remaining = Cooldown.Key;
		const float Duration = Cooldown.Value;

		if (Duration <= 0.0f)
		{
			continue;
		}

		const float Alpha = FMath::Clamp(
			Remaining / Duration,
			0.0f,
			1.0f
		);

		NewAlpha = FMath::Max(NewAlpha, Alpha);
	}

	SetSenseCooldownAlpha(NewAlpha);
}
#pragma endregion

#pragma region Sliding
void AFPSPlayerState::SetSlideActive(bool bActive)
{
	if (bSlideActive == bActive)
	{
		return;
	}

	bSlideActive = bActive;

	OnSlideStateChanged.Broadcast(
		bSlideActive,
		SlideCooldownAlpha
	);
}

void AFPSPlayerState::SetSlideCooldownAlpha(float NewAlpha)
{
	NewAlpha = FMath::Clamp(NewAlpha, 0.0f, 1.0f);

	if (FMath::IsNearlyEqual(SlideCooldownAlpha, NewAlpha, 0.001f))
	{
		return;
	}

	SlideCooldownAlpha = NewAlpha;

	OnSlideStateChanged.Broadcast(bSlideActive, SlideCooldownAlpha);
}

void AFPSPlayerState::HandleSlideCooldownTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		// Immediately update when cooldown begins.
		UpdateSlideCooldownAlpha();

		if (!GetWorldTimerManager().IsTimerActive(SlideCooldownTimerHandle))
		{
			GetWorldTimerManager().SetTimer(
				SlideCooldownTimerHandle,
				this,
				&AFPSPlayerState::UpdateSlideCooldownAlpha,
				0.05f,
				true
			);
		}
	}
	else
	{
		// Cooldown has expired.
		GetWorldTimerManager().ClearTimer(SlideCooldownTimerHandle);

		SetSlideCooldownAlpha(0.0f);
	}
}

void AFPSPlayerState::UpdateSlideCooldownAlpha()
{
	if (!FPSAbilitySystemComponent)
	{
		return;
	}

	FGameplayTagContainer CooldownTags;

	CooldownTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Utility.Slide.Cooldown")));

	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags);

	const TArray<TPair<float, float>> ActiveCooldowns = FPSAbilitySystemComponent->GetActiveEffectsTimeRemainingAndDuration(Query);

	if (ActiveCooldowns.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(SlideCooldownTimerHandle);
		SetSlideCooldownAlpha(0.0f);
		return;
	}

	float NewAlpha = 0.0f;

	for (const TPair<float, float>& Cooldown : ActiveCooldowns)
	{
		const float Remaining = Cooldown.Key;
		const float Duration = Cooldown.Value;

		if (Duration <= 0.0f)
		{
			continue;
		}

		const float Alpha = FMath::Clamp(
			Remaining / Duration,
			0.0f,
			1.0f
		);

		NewAlpha = FMath::Max(NewAlpha, Alpha);
	}

	SetSlideCooldownAlpha(NewAlpha);
}
#pragma endregion
