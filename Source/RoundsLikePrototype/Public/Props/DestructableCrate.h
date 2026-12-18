// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Props/DestructableActor.h"
#include "Props/Interfaces/ConveyorRider.h"
#include "DestructableCrate.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

USTRUCT()
struct FCrateFall
{
	GENERATED_BODY()

	UPROPERTY() double StartZ = 0.0;
	UPROPERTY() double EndZ = 0.0;
	UPROPERTY() double StartTime = 0.0;
	UPROPERTY() bool bFalling = false;
};

USTRUCT()
struct FConveyorDrive
{
	GENERATED_BODY()

	UPROPERTY() FVector2D StartXY = FVector2D::ZeroVector;
	UPROPERTY() FVector2D VelocityXY = FVector2D::ZeroVector;
	UPROPERTY() double StartTime = 0.0;
	UPROPERTY() bool bActive = false;
};

UCLASS()
class ROUNDSLIKEPROTOTYPE_API ADestructableCrate : public ADestructableActor, public IConveyorRider
{
	GENERATED_BODY()

public:

	ADestructableCrate();

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Overridden so we can wake any crates above it.
	virtual void OnDestroy_Implementation() override;

	// Server only.
	static void WakeCratesInBox(UWorld* World, const FBox& Bounds);

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere)
	double MaxFallDistance = 5000.0;

	UPROPERTY(ReplicatedUsing = OnRep_Fall)
	FCrateFall Fall;

	UFUNCTION()
	void OnRep_Fall();

	void CheckSupport();
	void WakeCratesAbove();
	void GetCratesAbove(TArray<ADestructableCrate*>& OutCrates) const;
	void SetZ(double Z);

	#pragma region Conveyor Belt
public:
	virtual void SetConveyorVelocity(const FVector& WorldVelocity, const AActor* Source) override;
	virtual void ClearConveyorVelocity(const AActor* Source) override;

private:
	UPROPERTY(ReplicatedUsing = OnRep_Conveyor)
	FConveyorDrive Conveyor;

	TWeakObjectPtr<const AActor> DrivingBelt;

	UFUNCTION()
	void OnRep_Conveyor();

	bool TickFall();
	void TickConveyor();
	void StopConveyorDrive();
	FVector GetConveyorLocation() const;
	bool IsPathBlocked(const FVector& Start, const FVector& End, const FVector2D& Velocity) const;
	#pragma endregion
};
