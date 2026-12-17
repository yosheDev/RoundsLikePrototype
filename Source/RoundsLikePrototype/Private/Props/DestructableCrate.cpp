// Copyright Jacob Jones 2026

#include "Props/DestructableCrate.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/WorldSettings.h"
#include "Net/UnrealNetwork.h"

static double ServerTime(const UWorld* World)
{
	const AGameStateBase* GS = World->GetGameState();
	return GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

ADestructableCrate::ADestructableCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(10.0f);

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetBoxExtent(FVector(50.0));
	Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Box->SetSimulatePhysics(false);
	RootComponent = Box;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Box);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADestructableCrate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADestructableCrate, Fall);
}

void ADestructableCrate::SetZ(double Z)
{
	FVector Location = GetActorLocation();
	Location.Z = Z;
	SetActorLocation(Location);
}

void ADestructableCrate::CheckSupport()
{
	if (!HasAuthority() || Fall.bFalling || IsActorBeingDestroyed()) return;

	const FVector Start = GetActorLocation();
	const FVector Extent = Box->GetScaledBoxExtent();
	const double Skin = 2.0;

	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CrateSupport), false, this);

	FHitResult Hit;
	const bool bHit = GetWorld()->SweepSingleByObjectType(
		Hit, Start, Start - FVector(0, 0, MaxFallDistance), GetActorQuat(),
		Objects, FCollisionShape::MakeBox(Extent - FVector(Skin)), Params);

	double EndZ = bHit ? Hit.Location.Z + Skin : Start.Z - MaxFallDistance;

	if (const ADestructableCrate* Below = Cast<ADestructableCrate>(Hit.GetActor()))
	{
		if (Below->Fall.bFalling)
		{
			EndZ = Below->Fall.EndZ + Below->Box->GetScaledBoxExtent().Z + Extent.Z;
		}
	}

	if (EndZ >= Start.Z - 1.0) return;

	Fall = { Start.Z, EndZ, ServerTime(GetWorld()), true };
	SetActorTickEnabled(true);
	ForceNetUpdate();

	WakeCratesAbove();
}

void ADestructableCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const double FallTime = FMath::Max(0.0, ServerTime(GetWorld()) - Fall.StartTime);
	const double Z = Fall.StartZ + 0.5 * GetWorld()->GetGravityZ() * FallTime * FallTime;
	SetZ(FMath::Max(Z, Fall.EndZ));

	if (Z > Fall.EndZ) return;

	SetActorTickEnabled(false);
	if (!HasAuthority()) return;

	Fall.bFalling = false;
	Fall.StartZ = Fall.EndZ;
	ForceNetUpdate();

	// Catches "fell out of the world" and floors removed mid-fall.
	if (Fall.EndZ < GetWorld()->GetWorldSettings()->KillZ) { Destroy(); return; }
	CheckSupport();
}

void ADestructableCrate::OnRep_Fall()
{
	if (Fall.bFalling)
	{
		SetActorTickEnabled(true);
	}
	else
	{
		SetActorTickEnabled(false);
		SetZ(Fall.EndZ);
	}
}

void ADestructableCrate::WakeCratesAbove()
{
	const FVector Extent = Box->GetScaledBoxExtent();
	const FVector Top = GetActorLocation() + FVector(0, 0, Extent.Z);
	const FVector Half(Extent.X - 2.0, Extent.Y - 2.0, 5.0);
	WakeCratesInBox(GetWorld(), FBox(Top - Half, Top + Half));
}

void ADestructableCrate::WakeCratesInBox(UWorld* World, const FBox& Bounds)
{
	if (!World || World->GetNetMode() == NM_Client) return;

	FBox Query = Bounds;
	Query.Max.Z += 10.0;

	TArray<FOverlapResult> Hits;
	World->OverlapMultiByObjectType(Hits, Query.GetCenter(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldDynamic),
		FCollisionShape::MakeBox(Query.GetExtent()));

	for (const FOverlapResult& Hit : Hits)
	{
		if (ADestructableCrate* Crate = Cast<ADestructableCrate>(Hit.GetActor()))
		{
			Crate->CheckSupport();
		}
	}
}

void ADestructableCrate::OnDestroy_Implementation()
{
	Super::OnDestroy_Implementation();

	if (!HasAuthority() || IsActorBeingDestroyed()) return;

	SetActorEnableCollision(false);
	WakeCratesAbove();
	Destroy();
}