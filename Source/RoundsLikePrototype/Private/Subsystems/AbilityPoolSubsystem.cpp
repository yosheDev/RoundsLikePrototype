// Copyright Jacob Jones 2026


#include "Subsystems/AbilityPoolSubsystem.h"
#include "Abilities/AbilityDefinition.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "UObject/PrimaryAssetId.h"
#include "Algo/Unique.h"

void UAbilityPoolSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UE_LOG(LogTemp, Warning, TEXT("AbilityPool: Initialize() ENTERED. LoadedFlag=%d"),
        bAreAbilityDefinitionsLoaded);

    RefreshAbilityDefinitions();

    UE_LOG(LogTemp, Warning, TEXT("AbilityPool: RefreshAbilityDefinitions finished. Found %d IDs."),
        AbilityIDs.Num());

    for (const FPrimaryAssetId& ID : AbilityIDs)
    {
        UE_LOG(LogTemp, Warning, TEXT("AbilityPool: Discovered ID: %s"), *ID.ToString());
    }

    if (AbilityIDs.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("AbilityPool: No AbilityDefinitions discovered. Cannot begin loading."));
        return;
    }

    UE_LOG(LogTemp, Warning, TEXT("AbilityPool: Calling LoadPrimaryAssets()."));

    UAssetManager::Get().LoadPrimaryAssets(
        AbilityIDs,
        {},
        FStreamableDelegate::CreateUObject(
            this,
            &UAbilityPoolSubsystem::OnAbilityDefinitionsLoaded
        )
    );

    UE_LOG(LogTemp, Warning, TEXT("AbilityPool: LoadPrimaryAssets() returned."));
}

void UAbilityPoolSubsystem::OnAbilityDefinitionsLoaded()
{
    UE_LOG(LogTemp, Warning, TEXT("AbilityPool: OnAbilityDefinitionsLoaded() ENTERED."));

    for (const FPrimaryAssetId& AbilityID : AbilityIDs)
    {
        const UAbilityDefinition* Definition =
            UAssetManager::Get().GetPrimaryAssetObject<UAbilityDefinition>(AbilityID);

        UE_LOG(LogTemp, Warning, TEXT("AbilityPool: Loaded [%s] -> %s"),
            *AbilityID.ToString(),
            Definition ? *Definition->GetName() : TEXT("NULL"));
    }

    bAreAbilityDefinitionsLoaded = true;

    UE_LOG(LogTemp, Warning, TEXT("AbilityPool: LoadedFlag set to TRUE. Broadcasting ready delegate."));

    OnAbilityDefinitionsReady.Broadcast();
}

void UAbilityPoolSubsystem::RefreshAbilityDefinitions()
{
    AbilityIDs.Reset();

    UAssetManager& AssetManager = UAssetManager::Get();

    AssetManager.GetPrimaryAssetIdList(
        FPrimaryAssetType(TEXT("AbilityDefinition")),
        AbilityIDs
    );

    // Ensure AbilityDefinition assets have been scanned.
    AssetManager.ScanPathsForPrimaryAssets(
        FPrimaryAssetType(TEXT("AbilityDefinition")),
        { TEXT("/Game/Abilities/Data") },
        UAbilityDefinition::StaticClass(),
        false,
        false,
        true
    );

    AssetManager.GetPrimaryAssetIdList(
        FPrimaryAssetType(TEXT("AbilityDefinition")),
        AbilityIDs
    );

    AbilityIDs.SetNum(Algo::Unique(AbilityIDs));

    UE_LOG(LogTemp, Warning, TEXT("Ability Pool: Found %d AbilityDefinitions"), AbilityIDs.Num());

    for (const FPrimaryAssetId& AbilityID : AbilityIDs)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("Ability Pool: Found [%s]"),
            *AbilityID.ToString()
        );
    }
}

TArray<FPrimaryAssetId> UAbilityPoolSubsystem::GetAbilityOffers(const FAbilityPoolContext& Context)
{
    TArray<FPrimaryAssetId> Offers;

    TArray<FPrimaryAssetId> EligibleAbilities = GetEligibleSkills(Context);

    // Determine which rarities even have available skills.
    
    for (int32 i = 0; i < 5; ++i)
    {
        FPrimaryAssetId Selected = FPrimaryAssetId();

        if (EligibleAbilities.Num() > 0)
        {
            // Determine which rarities can currently produce an ability.
            const TArray<EAbilityRarity> AvailableRarities = GetAvailableRarities(EligibleAbilities);
            UE_LOG(LogTemp, Error, TEXT("Ability Pool: Available rarities are:"));
            for (EAbilityRarity Rarity : AvailableRarities)
            {
                UE_LOG(LogTemp, Error, TEXT("Ability Pool: Available rarity: [%s]"), *UEnum::GetValueAsString(Rarity));
            }

            // Determine which rarity the skill selected will belong to.
            EAbilityRarity Rarity = RollAbilityRarity(AvailableRarities);
            UE_LOG(LogTemp, Error, TEXT("Ability Pool: Rarity to select from: [%s]"), *UEnum::GetValueAsString(Rarity));

            // Determing the skill that will be offered.
            Selected = RandomAbilityOfRarity(Rarity, EligibleAbilities);
            UE_LOG(LogTemp, Error, TEXT("Ability Pool: Skill selected is: [%s]"), *Selected.ToString());
        }

        // Select fallback abilities if previous methods fail.
        if (!Selected.IsValid())
        {
            Selected = SelectFallbackAbility(EligibleAbilities);
        }
        if (!Selected.IsValid())
        {
            UE_LOG(LogTemp, Error, TEXT("Ability Pool: Worst failure, unable to select any skills."));
            break;
        }

        Offers.Add(Selected);
        UE_LOG(LogTemp, Error, TEXT("Ability Pool: Skill added to offers: [%s]"), *Selected.ToString());

        // Prevent this ability from being offered twice during the same draft.
        EligibleAbilities.Remove(Selected);
    }

    return Offers;
}

TArray<FPrimaryAssetId> UAbilityPoolSubsystem::GetEligibleSkills(const FAbilityPoolContext& Context)
{
    UE_LOG(LogTemp, Warning, TEXT("Ability Pool: Player owned abilities:"));

    for (const FGameplayTag& OwnedTag : Context.OwnedAbilities)
    {
        UE_LOG(LogTemp, Warning, TEXT(" Owned: [%s]"), *OwnedTag.ToString());
    }

    TArray<FPrimaryAssetId> EligibleSkills;

    for (const FPrimaryAssetId& AbilityID : AbilityIDs)
    {
        UAbilityDefinition* Definition = UAssetManager::Get().GetPrimaryAssetObject<UAbilityDefinition>(AbilityID);

        if (!Definition){ 
            UE_LOG(LogTemp, Error, TEXT("AbilityPool: REJECTED [%s] - Definition is NULL."), *AbilityID.ToString()); 
            continue; }

        UE_LOG(LogTemp, Warning, TEXT("AbilityPool: Evaluating [%s]"), *AbilityID.ToString());

        // If this definition is NOT meant to ever appear in skill selection.
        if (Definition->bNeverAppearInSelection) { 
            UE_LOG(LogTemp, Warning, TEXT("AbilityPool: REJECTED [%s] - NeverAppearInSelection."), *AbilityID.ToString()); 
            continue; }

        // Player already owns this ability and it is limited to only one per player.
        if (Definition->bOnlyOnePerPlayer && Context.OwnedAbilities.HasTag(Definition->AbilityTag)){ UE_LOG(LogTemp, Error, TEXT("Ability Pool: [%s] is excluded. Set to one per player and player already has it."), *AbilityID.ToString());  continue; }

        // Player does not have all required dependencies.
        if (!Context.OwnedAbilities.HasAll(Definition->DependencyAbilities)){ continue; }

        // Player has an ability that prevents this ability from appearing.
        if (Context.OwnedAbilities.HasAny(Definition->BlockingAbilities)){ continue; }

        // This ability is unique and has already been claimed by another player.
        if (Definition->bIsUniqueAbility && ClaimedUniqueAbilities.Contains(AbilityID)){ continue; }

        UE_LOG(LogTemp, Warning, TEXT("AbilityPool: ELIGIBLE [%s]"), *AbilityID.ToString());

        EligibleSkills.Add(AbilityID);
    }

    return EligibleSkills;
}

TArray<EAbilityRarity> UAbilityPoolSubsystem::GetAvailableRarities(const TArray<FPrimaryAssetId>& EligibleAbilities) const
{
    TArray<EAbilityRarity> AvailableRarities;

    UAssetManager& AssetManager = UAssetManager::Get();

    for (const FPrimaryAssetId& AbilityID : EligibleAbilities)
    {
        const UAbilityDefinition* Definition = AssetManager.GetPrimaryAssetObject<UAbilityDefinition>(AbilityID);

        if (!Definition)
        {
            continue;
        }

        if (!AvailableRarities.Contains(Definition->Rarity))
        {
            AvailableRarities.Add(Definition->Rarity);
        }
    }

    return AvailableRarities;
}

EAbilityRarity UAbilityPoolSubsystem::RollAbilityRarity(const TArray<EAbilityRarity>& AvailableRarities) const
{
    const float Roll = FMath::FRandRange(0.0f, 100.0f);

    if (Roll <= RarityLegendaryPercentage)
    {
        if (AvailableRarities.Contains(EAbilityRarity::Legendary))
        {
            return EAbilityRarity::Legendary;
        }
        else
        {
            return RollAbilityRarity(AvailableRarities);
        }
    }

    else if (Roll <= RarityRarePercentage)
    {
        if (AvailableRarities.Contains(EAbilityRarity::Rare))
        {
            return EAbilityRarity::Rare;
        }
        else
        {
            return RollAbilityRarity(AvailableRarities);
        }
    }

    else if (Roll <= RarityUncommonPercentage)
    {
        if (AvailableRarities.Contains(EAbilityRarity::Uncommon))
        {
            return EAbilityRarity::Uncommon;
        }
        else
        {
            return RollAbilityRarity(AvailableRarities);
        }
    }

    return EAbilityRarity::Common;
}

FPrimaryAssetId UAbilityPoolSubsystem::RandomAbilityOfRarity(EAbilityRarity Rarity, const TArray<FPrimaryAssetId>& EligibleAbilities) const
{
    TArray<FPrimaryAssetId> MatchingAbilities;

    UAssetManager& AssetManager = UAssetManager::Get();

    for (const FPrimaryAssetId& AbilityID : EligibleAbilities)
    {
        const UAbilityDefinition* Definition = AssetManager.GetPrimaryAssetObject<UAbilityDefinition>(AbilityID);

        if (!Definition){ continue; }

        if (Definition->Rarity == Rarity)
        {
            MatchingAbilities.Add(AbilityID);
        }
    }

    if (MatchingAbilities.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("Ability Pool: No ability of desired rarity. Selecting random eligible ability."));

        if (EligibleAbilities.IsEmpty())
        {
            return FPrimaryAssetId();
        }

        const int32 RandomIndex = FMath::RandRange(0, EligibleAbilities.Num() - 1);
        return EligibleAbilities[RandomIndex];
    }

    const int32 RandomIndex = FMath::RandRange(0, MatchingAbilities.Num() - 1);

    return MatchingAbilities[RandomIndex];
}

FPrimaryAssetId UAbilityPoolSubsystem::SelectFallbackAbility(const TArray<FPrimaryAssetId>& EligibleAbilities) const
{
    UE_LOG(LogTemp, Warning, TEXT("Ability Pool: Selecting fallback ability."));

    // First, try selecting from eligible abilities.
    if (!EligibleAbilities.IsEmpty())
    {
        const int32 RandomIndex = FMath::RandRange(0, EligibleAbilities.Num() - 1);
        return EligibleAbilities[RandomIndex];
    }

    // If none are eligible, fall back to the entire ability pool.
    if (!AbilityIDs.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("Ability Pool: No eligible abilities. Selecting from entire pool."));

        return RandomAbilityOfRarity(EAbilityRarity::Common, AbilityIDs);
    }

    UE_LOG(LogTemp, Error, TEXT("Ability Pool: Entire ability pool is empty."));
    return FPrimaryAssetId();
}

