// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Shockwave.generated.h"

class UGameplayEffect;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API AShockwave : public AActor
{
	GENERATED_BODY()

public:
	AShockwave();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Shockwave")
	void Initialize(const FVector& InOrigin, double InStartServerTime);

	UPROPERTY(EditDefaultsOnly, Category = "Default | Gas Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

protected:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0"))
	float ExpansionSpeed = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0"))
	float MaxRadius = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0"))
	float RingThickness = 150.0f;

	/** Players whose feet are above Origin.Z + this are safe. Mario style hitbox. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shockwave", meta = (ClampMin = "0"))
	float WaveHeight = 10.0f;

	// Handles visuals for the ring.
	UFUNCTION(BlueprintImplementableEvent, Category = "Shockwave")
	void UpdateShockwaveVisual(float CurrentRadius, float Thickness);

	UFUNCTION(BlueprintNativeEvent, Category = "Shockwave")
	void OnPawnHit(APawn* HitPawn);
	virtual void OnPawnHit_Implementation(APawn* HitPawn);

private:
	void CheckPlayers(double PreviousRadius, double CurrentRadius);

	FVector Origin = FVector::ZeroVector;
	double StartServerTime = 0.0;
	double PreviousRadius = 0.0;
	bool bInitialized = false;

	TSet<TWeakObjectPtr<APawn>> AlreadyHitPawns;
};