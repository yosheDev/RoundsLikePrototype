// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ConveyorBelt.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API AConveyorBelt : public AActor
{
	GENERATED_BODY()

	#pragma region Components
protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> BeltSurface;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BeltMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> RiderZone;
	#pragma endregion

public:

	AConveyorBelt();

	virtual void Tick(float DeltaSeconds) override;

	FVector GetBeltVelocity() const { return GetActorForwardVector() * BeltSpeed; }
protected:
	virtual void BeginPlay() override;

	// Speed that belt moves along the X axis.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conveyor")
	float BeltSpeed = 150.0f;

	// How quickly physics objects match the belt speed.
	UPROPERTY(EditAnywhere, Category = "Conveyor")
	float PhysicsGrip = 5.0f;

	UFUNCTION()
	void OnRiderBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRiderEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex);

private:
	static bool CanRide(const AActor* Candidate);
	void AddRider(AActor* Candidate);
	void DriveRider(AActor& Rider, const FVector& BeltVelocity, float DeltaSeconds) const;
	void CheckInitialOverlaps();
	TSet<TWeakObjectPtr<AActor>> Riders;
};