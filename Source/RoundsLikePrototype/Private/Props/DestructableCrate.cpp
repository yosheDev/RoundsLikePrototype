// Copyright Jacob Jones 2026

#include "Props/DestructableCrate.h"
#include "Props/Interfaces/ConveyorRider.h"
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
	DOREPLIFETIME(ADestructableCrate, Conveyor);
}

void ADestructableCrate::OnRep_Fall()
{
	if (Fall.bFalling)
	{
		SetActorTickEnabled(true);
	}
	else
	{
		SetActorTickEnabled(Conveyor.bActive);
		SetZ(Fall.EndZ);
	}
}

void ADestructableCrate::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority()) return;

	GetWorldTimerManager().SetTimerForNextTick(this, &ADestructableCrate::CheckSupport);
}

void ADestructableCrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Conveyor.bActive)
	{
		TickConveyor();
	}

	const bool bStillFalling = TickFall();
	if (!IsActorBeingDestroyed())
	{
		SetActorTickEnabled(bStillFalling || Conveyor.bActive);
	}
}

bool ADestructableCrate::TickFall()
{
	if (!Fall.bFalling) return false;

	const double FallTime = FMath::Max(0.0, ServerTime(GetWorld()) - Fall.StartTime);
	const double FallZ = Fall.StartZ + 0.5 * GetWorld()->GetGravityZ() * FallTime * FallTime;
	SetZ(FMath::Max(FallZ, Fall.EndZ));

	if (FallZ > Fall.EndZ) return true;
	if (!HasAuthority()) return false;

	Fall.bFalling = false;
	Fall.StartZ = Fall.EndZ;
	ForceNetUpdate();

	// Respect world KillZ.
	if (Fall.EndZ < GetWorld()->GetWorldSettings()->KillZ) { Destroy(); return false; }
	CheckSupport();
	return Fall.bFalling;
}

#pragma region Conveyor Belt
void ADestructableCrate::OnRep_Conveyor()
{
	if (Conveyor.bActive)
	{
		SetActorTickEnabled(true);
		return;
	}

	FVector Location = GetActorLocation();
	Location.X = Conveyor.StartXY.X;
	Location.Y = Conveyor.StartXY.Y;
	SetActorLocation(Location);
	SetActorTickEnabled(Fall.bFalling);
}

FVector ADestructableCrate::GetConveyorLocation() const
{
	const double ElapsedTime = FMath::Max(0.0, ServerTime(GetWorld()) - Conveyor.StartTime);
	const FVector2D PlanarLocation = Conveyor.StartXY + Conveyor.VelocityXY * ElapsedTime;
	return FVector(PlanarLocation.X, PlanarLocation.Y, GetActorLocation().Z);
}

void ADestructableCrate::TickConveyor()
{
	const FVector NewLocation = GetConveyorLocation();
	if (HasAuthority() && IsPathBlocked(GetActorLocation(), NewLocation, Conveyor.VelocityXY))
	{
		StopConveyorDrive();
		return;
	}
	SetActorLocation(NewLocation);
}

bool ADestructableCrate::IsPathBlocked(const FVector& Start, const FVector& End, const FVector2D& Velocity) const
{
	if (Start.Equals(End)) return false;

	const double Skin = 2.0;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CrateConveyorPath), false, this);

	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, GetActorQuat(), Objects,
		FCollisionShape::MakeBox(Box->GetScaledBoxExtent() - FVector(Skin)), Params);

	for (const FHitResult& Hit : Hits)
	{
		// Crates moving in lockstep with us can't collide with us; ignoring them avoids stutter in a row of crates.
		const ADestructableCrate* OtherCrate = Cast<ADestructableCrate>(Hit.GetActor());
		if (OtherCrate && OtherCrate->Conveyor.bActive && OtherCrate->Conveyor.VelocityXY.Equals(Velocity, 0.1))
		{
			continue;
		}
		return true;
	}
	return false;
}

void ADestructableCrate::SetConveyorVelocity(const FVector& WorldVelocity, const AActor* Source)
{
	if (!HasAuthority() || IsActorBeingDestroyed()) return;

	const FVector2D PlanarVelocity(WorldVelocity.X, WorldVelocity.Y);

	if (Conveyor.bActive)
	{
		// First belt to claim the crate keeps it until it leaves that belt.
		if (DrivingBelt.IsValid() && DrivingBelt != Source) return;
		if (Conveyor.VelocityXY.Equals(PlanarVelocity, 0.1)) return;
	}

	const FVector Location = GetActorLocation();
	const FVector Lookahead(PlanarVelocity.X * 0.1, PlanarVelocity.Y * 0.1, 0.0);
	if (IsPathBlocked(Location, Location + Lookahead, PlanarVelocity)) return; // belt retries next tick

	Conveyor = { FVector2D(Location.X, Location.Y), PlanarVelocity, ServerTime(GetWorld()), true };
	DrivingBelt = Source;
	SetActorTickEnabled(true);
	ForceNetUpdate();

	// Anything stacked on top rides along.
	TArray<ADestructableCrate*> CratesAbove;
	GetCratesAbove(CratesAbove);
	for (ADestructableCrate* CrateAbove : CratesAbove)
	{
		CrateAbove->SetConveyorVelocity(WorldVelocity, Source);
	}
}

void ADestructableCrate::ClearConveyorVelocity(const AActor* Source)
{
	if (!HasAuthority() || !Conveyor.bActive || DrivingBelt != Source) return;
	StopConveyorDrive();
}

void ADestructableCrate::StopConveyorDrive()
{
	const FVector Location = GetActorLocation();
	const AActor* Source = DrivingBelt.Get();

	// Bake the final position so clients snap to the same spot.
	Conveyor = { FVector2D(Location.X, Location.Y), FVector2D::ZeroVector, ServerTime(GetWorld()), false };
	DrivingBelt.Reset();
	ForceNetUpdate();

	TArray<ADestructableCrate*> CratesAbove;
	GetCratesAbove(CratesAbove);
	for (ADestructableCrate* CrateAbove : CratesAbove)
	{
		CrateAbove->ClearConveyorVelocity(Source);
	}

	// Off the end of the belt (or blocked): fall if nothing is underneath anymore.
	CheckSupport();
}


#pragma endregion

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

void ADestructableCrate::WakeCratesAbove()
{
	const FVector Extent = Box->GetScaledBoxExtent();
	const FVector Top = GetActorLocation() + FVector(0, 0, Extent.Z);
	const FVector Half(Extent.X - 2.0, Extent.Y - 2.0, 5.0);
	WakeCratesInBox(GetWorld(), FBox(Top - Half, Top + Half));
}

void ADestructableCrate::GetCratesAbove(TArray<ADestructableCrate*>& OutCrates) const
{
	const FVector Extent = Box->GetScaledBoxExtent();
	const FVector QueryCenter = GetActorLocation() + FVector(0, 0, Extent.Z + 5.0);
	const FVector QueryHalfExtent(Extent.X - 2.0, Extent.Y - 2.0, 5.0);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(CratesAbove), false, this);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, QueryCenter, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldDynamic), FCollisionShape::MakeBox(QueryHalfExtent), Params);

	for (const FOverlapResult& Hit : Hits)
	{
		if (ADestructableCrate* Crate = Cast<ADestructableCrate>(Hit.GetActor()))
		{
			OutCrates.AddUnique(Crate);
		}
	}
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

void ADestructableCrate::SetZ(double Z)
{
	FVector Location = GetActorLocation();
	Location.Z = Z;
	SetActorLocation(Location);
}

void ADestructableCrate::OnDestroy_Implementation()
{
	Super::OnDestroy_Implementation();

	if (!HasAuthority() || IsActorBeingDestroyed()) return;

	SetActorEnableCollision(false);
	WakeCratesAbove();
	Destroy();
}