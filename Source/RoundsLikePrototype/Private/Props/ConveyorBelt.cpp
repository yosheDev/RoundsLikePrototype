// Copyright Jacob Jones 2026


#include "Props/ConveyorBelt.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Props/Interfaces/ConveyorRider.h"

AConveyorBelt::AConveyorBelt()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	BeltSurface = CreateDefaultSubobject<UBoxComponent>(TEXT("BeltSurface"));
	BeltSurface->SetBoxExtent(FVector(200.0, 50.0, 10.0));
	BeltSurface->SetCollisionProfileName(TEXT("BlockAll"));
	RootComponent = BeltSurface;

	BeltMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeltMesh"));
	BeltMesh->SetupAttachment(BeltSurface);
	BeltMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	RiderZone = CreateDefaultSubobject<UBoxComponent>(TEXT("RiderZone"));
	RiderZone->SetupAttachment(BeltSurface);
	RiderZone->SetBoxExtent(FVector(200.0, 50.0, 8.0));
	RiderZone->SetRelativeLocation(FVector(0.0, 0.0, 15.0));

	RiderZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	RiderZone->SetCollisionObjectType(ECC_GameTraceChannel2); // "ConveyorBelt" custom object channel. This MUST NOT be WorldStatic or WorldDynamic or else crates will fall onto the zone instead of visible mesh.
	RiderZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	RiderZone->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	RiderZone->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
}

void AConveyorBelt::BeginPlay()
{
	Super::BeginPlay();

	// SERVER ONLY
	if (GetNetMode() == NM_Client) return;

	RiderZone->OnComponentBeginOverlap.AddDynamic(this, &AConveyorBelt::OnRiderBeginOverlap);
	RiderZone->OnComponentEndOverlap.AddDynamic(this, &AConveyorBelt::OnRiderEndOverlap);

	// Wait until next tick to check for initial overlaps.
	GetWorldTimerManager().SetTimerForNextTick(this, &AConveyorBelt::CheckInitialOverlaps);
}

void AConveyorBelt::CheckInitialOverlaps()
{
	TArray<AActor*> InitialActors;
	RiderZone->GetOverlappingActors(InitialActors);
	for (AActor* InitialActor : InitialActors)
	{
		AddRider(InitialActor);
	}
}

bool AConveyorBelt::CanRide(const AActor* Candidate)
{
	if (!Candidate) return false;
	if (Candidate->Implements<UConveyorRider>()) return true;
	
	// If does not have interface, only accept physics actors.
	const UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Candidate->GetRootComponent());
	return RootPrimitive && RootPrimitive->IsSimulatingPhysics();
}

void AConveyorBelt::AddRider(AActor* Candidate)
{
	if (Candidate == this || !CanRide(Candidate)) return;

	Riders.Add(Candidate);
	SetActorTickEnabled(true);
}

void AConveyorBelt::OnRiderBeginOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	AddRider(OtherActor);
}

void AConveyorBelt::OnRiderEndOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32)
{
	if (!OtherActor || RiderZone->IsOverlappingActor(OtherActor)) return;

	Riders.Remove(OtherActor);

	if (IConveyorRider* Rider = Cast<IConveyorRider>(OtherActor))
	{
		Rider->ClearConveyorVelocity(this);
	}
}

void AConveyorBelt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FVector BeltVelocity = GetActorForwardVector() * BeltSpeed;

	for (auto Iterator = Riders.CreateIterator(); Iterator; ++Iterator)
	{
		AActor* Rider = Iterator->Get();
		if (!IsValid(Rider))
		{
			Iterator.RemoveCurrent();
			continue;
		}

		DriveRider(*Rider, BeltVelocity, DeltaSeconds);
	}

	if (Riders.IsEmpty())
	{
		SetActorTickEnabled(false);
	}
}

void AConveyorBelt::DriveRider(AActor& Rider, const FVector& BeltVelocity, float DeltaSeconds) const
{
	if (IConveyorRider* ConveyorRider = Cast<IConveyorRider>(&Rider))
	{
		ConveyorRider->SetConveyorVelocity(BeltVelocity, this);
		return;
	}

	// Fallback for physics actors.
	if (UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(Rider.GetRootComponent()))
	{
		if (RootPrimitive->IsSimulatingPhysics())
		{
			const FVector CurrentVelocity = RootPrimitive->GetPhysicsLinearVelocity();
			FVector TargetVelocity = BeltVelocity;
			TargetVelocity.Z = CurrentVelocity.Z;
			RootPrimitive->SetPhysicsLinearVelocity(FMath::VInterpTo(CurrentVelocity, TargetVelocity, DeltaSeconds, PhysicsGrip));
		}
	}
}