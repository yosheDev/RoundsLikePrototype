// Copyright Jacob Jones 2026


#include "Components/MatchEconomyComponent.h"
#include "Components/BottlecapAllocationData.h"
#include "UI/Drafting/BottlecapReturnLocation.h"
#include "FPSHudController.h"
#include "FPSPlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

UMatchEconomyComponent::UMatchEconomyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	SetIsReplicatedByDefault(true);
}

void UMatchEconomyComponent::BeginPlay()
{
	Super::BeginPlay();

    InitializeBottlecapAllocations();
}

void UMatchEconomyComponent::InitializeBottlecapAllocations()
{
    BottlecapAllocations.Empty();
    for (uint8 i = 0; i < MaxBottlecaps; i++)
    {
        BottlecapAllocations.Add(false);
    }

    AvailableBottlecapIndices.Empty();
    for (uint8 i = 0; i < MaxBottlecaps; i++)
    {
        AvailableBottlecapIndices.Add(i);
    }

    SetBottlecaps(MaxBottlecaps);
}

void UMatchEconomyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UMatchEconomyComponent, CurrentAbilityOffers);
    DOREPLIFETIME(UMatchEconomyComponent, CurrentHoveredStatID);
}

void UMatchEconomyComponent::OnRep_CurrentAbilityOffers()
{
    if (!PC)
    {
        PC = GetPlayerController();
    }

    if (!IsValid(PC))
    {
        return;
    }

    AFPSHudController* HUD = PC->GetHUD<AFPSHudController>();

    if (IsValid(HUD))
    {
        HUD->RefreshAbilitySelection();
    }
}

void UMatchEconomyComponent::SetBottlecaps(uint8 Amount)
{
	AvailableBottlecaps = Amount;
}

bool UMatchEconomyComponent::CanAllocateBottlecaps(uint8 Amount)
{
    uint8 AvailableBottlecapsAmount = 0;
    TArray<uint8> NewAvailableBottlecapIndices;

    for (int32 i = 0; i < BottlecapAllocations.Num(); i++)
    {
        // If is not allocated.
        if (!BottlecapAllocations[i])
        {
            AvailableBottlecapsAmount++;
            NewAvailableBottlecapIndices.Add(i);
            UE_LOG(LogTemp, Log, TEXT("New AvailableBottlecapIndices: [%d]"), i);
        }
    }

    AvailableBottlecapIndices = NewAvailableBottlecapIndices;
    AvailableBottlecaps = AvailableBottlecapsAmount;

    if (AvailableBottlecapsAmount >= Amount)
    {
        return true;
    }
    else
    {
        return false;
    }
}

void UMatchEconomyComponent::RequestAllocateBottlecaps(uint8 Amount, int32 WidgetID, const TArray<FBottlecapReturnLocation>& AllocationLocations, AFPSPlayerState* RequestingPlayer)
{
    if (!GetOwner()->HasAuthority()){ return; }

    // Cannot Allocate?
    if (!CanAllocateBottlecaps(Amount))
    {
        // Tell requesting player it failed. NOTE: probably dont need this and can remove. Remove later if stuff works fine, just have the return only.
        if (RequestingPlayer)
        {
            RequestingPlayer->Client_AllocationFailed(WidgetID);
        }

        return;
    }

    // Tell client that the allocation has succeeded (so they can update their local bIsAllocated.)
    if (RequestingPlayer)
    {
        RequestingPlayer->Client_AllocationSucceeded(WidgetID);
    }

    // Allocate
    
    // Allocation Variables
    uint8 AvailableBottlecapsAmount = 0;
    TArray<uint8> ReturnAvailableBottlecapIndices = AvailableBottlecapIndices;
    TArray<int32> IndicesToAllocate;


    // Allocate from available indices.
    for (int32 i = 0; i < Amount; i++)
    {
        //UE_LOG(LogTemp, Log, TEXT("i in Amount Loop: [%d]"), i);
        if (AvailableBottlecapIndices.IsValidIndex(i))
        {
            //UE_LOG(LogTemp, Log, TEXT("Available Indices: [%d]"), AvailableBottlecapIndices[i]);
            IndicesToAllocate.Add(AvailableBottlecapIndices[i]);
        }
    }

    // Create new allocation data. (WidgetID tied with the indices it has allocated to it.)
    FBottlecapAllocationData NewAllocationData = FBottlecapAllocationData(WidgetID, IndicesToAllocate);
    AllocationData.Add(NewAllocationData.WidgetID, NewAllocationData);

    // Add offset to allocation locations based on Amount
    const TArray<FBottlecapReturnLocation>& AdjustedAllocationLocations = ApplyOffsetsByCost(Amount, AllocationLocations);

    for (int32 i = 0; i < IndicesToAllocate.Num(); i++)
    {
        BottlecapAllocations[IndicesToAllocate[i]] = true;
        AvailableBottlecapIndices.Remove(IndicesToAllocate[i]);
        AvailableBottlecaps--;
        
        Multicast_UpdateBottlecapHUD(IndicesToAllocate[i], AdjustedAllocationLocations[i]);
    }
}

void UMatchEconomyComponent::RequestDeallocateBottlecaps(int32 WidgetID)
{
    if (!(GetOwner()->HasAuthority())){ return; }

    // Get HUD Reference
    if (!PC)
    {
        PC = GetPlayerController();
        if (!PC) { return; }
    }
    AFPSHudController* HUD = PC->GetHUD<AFPSHudController>();

    TArray<FBottlecapReturnLocation> ReturnLocations;

    // Get deallocation indices by WidgetID.
    if (FBottlecapAllocationData* DataPtr = AllocationData.Find(WidgetID))
    {
        FBottlecapAllocationData Data = *DataPtr;

        if (HUD)
        {
            ReturnLocations = HUD->GetBottlecapReturnLocations((uint8)(Data.AllocatedIndices).Num());
        }

        for (int32 i = 0; i < Data.AllocatedIndices.Num(); i++)
        {
            // Deallocate the indices.
            BottlecapAllocations[Data.AllocatedIndices[i]] = false;
            AvailableBottlecapIndices.Add(Data.AllocatedIndices[i]);
            AvailableBottlecaps++;

            // Update DraftingUI NOTE NEED TO MAKE FUNCTION TO GET LOCATION TO GO TO
            
            Multicast_UpdateBottlecapHUD(Data.AllocatedIndices[i], ReturnLocations[i], true);

            
        }

        // Remove entry from TMap AllocationData
        int32 RemovedAmount = AllocationData.Remove(Data.WidgetID); 
    }
    else
    {
        // Key does not exist.
        UE_LOG(LogTemp, Error, TEXT("ERROR: Tried to deallocate bottlecaps using a WidgetID that is not a key in AllocationData."));
        return;
    }
}

void UMatchEconomyComponent::Multicast_UpdateBottlecapHUD_Implementation(uint8 BottlecapID, FBottlecapReturnLocation AllocationLocation, bool bIsDeallocating = false)
{
    // UDraftingUI only needs to know which bottlecap is moving and where. Does not need to know anything else.
    
    // Get HUD Reference
    if (!PC)
    {
        PC = GetPlayerController();
        if (!PC) { return; }
    }
    AFPSHudController* HUD = PC->GetHUD<AFPSHudController>();

    if (HUD)
    {
        HUD->BeginTranslateBottlecap(BottlecapID, AllocationLocation, bIsDeallocating);
        UE_LOG(LogTemp, Error, TEXT("Component BeginTranslateBottlecap %d"), BottlecapID);
    }
}

TArray<FBottlecapReturnLocation> UMatchEconomyComponent::ApplyOffsetsByCost(uint8 Amount, TArray<FBottlecapReturnLocation> InArray)
{
    TArray<FBottlecapReturnLocation> ReturnOffsets = InArray;

    if (Amount <= 1)
    {
        return ReturnOffsets;
    }

    if (Amount == 2)
    {
        FBottlecapReturnLocation NewLocation;
        NewLocation.SlotIndex = ReturnOffsets[0].SlotIndex;
        NewLocation.Location = ReturnOffsets[0].Location + FVector2D(25.0f, 50.0f);
        ReturnOffsets[0] = NewLocation;

        NewLocation.SlotIndex = ReturnOffsets[1].SlotIndex;
        NewLocation.Location = ReturnOffsets[1].Location + FVector2D(-25.0f, -50.0f);
        ReturnOffsets[1] = NewLocation;

        return ReturnOffsets;
    }

    if (Amount == 3)
    {
        FBottlecapReturnLocation NewLocation;
        NewLocation.SlotIndex = ReturnOffsets[0].SlotIndex;
        NewLocation.Location = ReturnOffsets[0].Location + FVector2D(5.0f, 35.0f);
        ReturnOffsets[0] = NewLocation;

        NewLocation.SlotIndex = ReturnOffsets[1].SlotIndex;
        NewLocation.Location = ReturnOffsets[1].Location + FVector2D(-35.0f, -35.0f);
        ReturnOffsets[1] = NewLocation;

        NewLocation.SlotIndex = ReturnOffsets[2].SlotIndex;
        NewLocation.Location = ReturnOffsets[2].Location + FVector2D(35.0f, -35.0f);
        ReturnOffsets[2] = NewLocation;

        return ReturnOffsets;
    }

    return ReturnOffsets;
}

#pragma region Replicate Hovered Stat Upgrade UI
void UMatchEconomyComponent::OnRep_CurrentHoveredStat()
{
    UpdateLocalHoveredStatUI();
}

void UMatchEconomyComponent::Server_SetHoveredStat_Implementation(int32 WidgetID)
{
    UE_LOG(LogTemp, Warning, TEXT("DraftUILog: EconomyComponent Set Hovered Stat. ID is [%d]"), WidgetID);
    CurrentHoveredStatID = WidgetID;

    // The server does NOT get an OnRep call for its own replicated property, so explicitly update the server's local UI here.
    UpdateLocalHoveredStatUI();
}

void UMatchEconomyComponent::UpdateLocalHoveredStatUI()
{
    UWorld* World = GetWorld();
    if (!World) { return; }

    if (!PC){ PC = GetPlayerController(); }
    if (!PC) { return; }

    if (PC->IsLocalPlayerController())
    {
        UE_LOG(LogTemp, Log, TEXT("DraftUILog: [%s] MatchEconomyComponent::UpdateLocalHoeveredStatUI()"), PC->HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"));

        AFPSHudController* HUD = PC->GetHUD<AFPSHudController>();

        UDraftingUI* DraftingUI = HUD->GetDraftingWidget();

        if (!DraftingUI) { return; }

        DraftingUI->SetHoveredStatTextByID(CurrentHoveredStatID);
    }
}
#pragma endregion

APlayerController* UMatchEconomyComponent::GetPlayerController()
{
    UWorld* World = GetWorld();
    if (World)
    {
        APlayerController* Controller = UGameplayStatics::GetPlayerController(World, 0);
        if (Controller && Controller->IsLocalPlayerController())
        {
            return Controller;
        }
    }
    
    return nullptr;  
}

