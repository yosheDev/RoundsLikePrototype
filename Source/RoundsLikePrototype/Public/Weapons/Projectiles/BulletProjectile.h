// Copyright Jacob Jones 2026

#pragma once

// Preprocessor Directives
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "Math/Color.h"
#include "Weapons/Projectiles/BulletSpec.h"
#include "Weapons/Projectiles/ProjectileSpawnData.h"
#include "GameplayEffectTypes.h"
#include "GameplayAbilitySpec.h"
#include "BulletProjectile.generated.h"

// Forward Declarations
class UNiagaraSystem;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API ABulletProjectile : public AActor
{
	GENERATED_BODY()
	
#pragma region Components
protected:
	/** The collision used for Hit events. Mostly for environmental collisions. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USphereComponent> SphereHitCollision;

	/** The collision used for Overlap events. Mostly used for hitbox interaction. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USphereComponent> SphereOverlapCollision;

	/** The primary Visual Effect of the projectile. Acts as the main visual body. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UNiagaraComponent> NiagaraComponent;

	/** Only spawned and used if player has Incantation skill. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UNiagaraComponent> SpawnedIncantationVFXComponent;

#pragma endregion

public:	

	ABulletProjectile();

	// Initializes attributes relevant to local projectile(movement, size, traits)
	void InitializeBulletData(FProjectileSpawnData SpawnData);

	// Returns distance the bullet has travelled from its spawn location.
	UFUNCTION()
	float GetBulletTravelDistance() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor FriendlyColor = FLinearColor(0.0f, 0.498f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor HostileColor = FLinearColor(0.694f, 0.039f, 0.022f, 1.0f);
	
protected:

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaTime) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	#pragma region Calculations
	UFUNCTION()
	FVector CalculateTrajectoryPosition(float Time);
	FVector CalculateTrajectoryVelocity(float Time);
	float CalculateTrajectorySpeed() const;

	UFUNCTION()
	bool MoveProjectileWithCollision(const FVector& PreviousPosition, const FVector& NewPosition);

	UFUNCTION()
	void DrawDebugTrajectory();

	FVector TrajectoryOrigin;
	FVector TrajectoryDirection;
	FVector TrajectoryArcDirection;
	float TrajectoryArcStrength = 1.0f;

	UPROPERTY()
	FVector CurrentVelocity;

	UPROPERTY()
	float CurrentTrajectorySpeed = 0.0f;

	UPROPERTY()
	float ProjectileTime = 0.0f;

	UPROPERTY()
	FVector PreviousTrajectoryPosition = FVector::ZeroVector;

	// Accumulates the travel distance.
	UPROPERTY()
	float BulletTravelDistance = 0.0f;

	// The time the designed arc ended.
	UPROPERTY()
	float ArcEndTime = 0.0f;

	#pragma region Natural Trajectory Transition

	UPROPERTY()
	bool bHasEnteredNaturalTrajectory = false;

	// Exact point at the end of the designed arc.
	UPROPERTY()
	FVector NaturalTrajectoryOrigin = FVector::ZeroVector;

	// Exact velocity at the end of the designed arc.
	UPROPERTY()
	FVector NaturalTrajectoryInitialVelocity = FVector::ZeroVector;

	UPROPERTY()
	float NaturalTrajectoryTime = 0.0f;

	UFUNCTION()
	void TransitionToNaturalTrajectory();

	#pragma endregion

	UFUNCTION()
	void BounceProjectile(const FHitResult& Hit);

	// Records if has bounced, as after bouncing trajectory becomes more physics like with no arcs or anything.
	UPROPERTY()
	bool bHasBounced = false;

	UPROPERTY()
	FVector PostBounceVelocity = FVector::ZeroVector;

	UPROPERTY()
	uint8 BounceCount = 0;
	#pragma endregion

	UFUNCTION()
	void DestroyUponHitCollision();

	UFUNCTION()
	void OnComponentBeginOverlapEvent(UPrimitiveComponent* OverlappedComponent, 
		AActor* OtherActor, 
		UPrimitiveComponent* OtherComp, 
		int32 OtherBodyIndex, 
		bool bFromSweep, 
		const FHitResult& SweepResult);

	/** Triggers when a CLIENT-only predicted projectile hits a target. Affects damage display, but will be corrected when the server replicates health. */
	UFUNCTION()
	void PredictDamage(AActor* Target);

	/** Triggers when the projectile hits a target on the SERVER. Authoratative damage event. */
	UFUNCTION()
	void ApplyDamage(AActor* Target);

protected:

	/** Bullet attributes from GunplayAttributeSet. */
	UPROPERTY(ReplicatedUsing = OnRep_BulletData)
	FProjectileSpawnData BulletData;

	UFUNCTION()
	void OnRep_BulletData();

	#pragma region Incantation
protected:
	// The scale coefficient for the incantation ability.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon | Skills")
	float IncantationScaleCoefficient = 2.0f;

private:
	// When IncantationSystem is done loading from memory. Used to spawn and attach to projectile.
	void OnIncantationSystemLoaded();
	#pragma endregion

	#pragma region Bubble Bullets
protected:
	// Stores if bullet is a bubble bullet or not.
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIsBubbleBullet = false;

	// Stores the initial speed so that is can be used for calculations after ArcDistance.
	UPROPERTY(VisibleAnywhere)
	float InitialTrajectorySpeed = 0.0f;
	#pragma endregion

	#pragma region Stinkbomb
	protected:
		void SpawnStinkCloud();

	#pragma endregion
public:

	//	TODO: When I was trying to make stuff work, I ended up needing the UGameplayEffect here and not just the handle...Why? How bad is this? Can I avoid it?

	/** Spec Handle for the Gameplay Effect that this projectile will deliver. Also contains context towards the instigator(pawn) and source object(weapon). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	FGameplayEffectSpecHandle GameplayEffectSpec;

	/** Literal class of the Gameplay Effect that this projectile will deliver. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<class UGameplayEffect> ProjectileGameplayEffect;

	/** Literal class of the APeriodicVolumeDamage class for stinkbomb AOE skill. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon | Skills", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<class APeriodicVolumeDamage> StinkbombActorClass;

	/** Literal class of the APeriodicVolumeDamage class for explosion AOE skill. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon | Skills", meta = (AllowPrivateAccess = "true"))
	TSubclassOf<class APeriodicVolumeDamage> ExplosiveActorClass;
	
	// VFX to load and attach to bullets if player has incantation skill.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon | Skills", meta = (AllowPrivateAccess = "true"))
	TSoftObjectPtr<UNiagaraSystem> IncantationVFX;

	/** Is this projectile a purely predicted projectile (on clients only)? */
	UPROPERTY()
	bool bPredictedProjectile = false;

	/** Spec Handle for the Gameplay Ability that triggered this projectile to spawn in the first place. */
	UPROPERTY()
	FGameplayAbilitySpecHandle SourceAbilityHandle;

	/** Tracks the state, network authority, and prediction status of a specific ability activation. Holds networking and prediction info. */
	UPROPERTY()
	FGameplayAbilityActivationInfo SourceActivationInfo;

	#pragma region Audio
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> BasicVictimHurtSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> BasicShooterHitSound;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Audio")
	USoundBase* GetVictimHurtSound();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Audio")
	USoundBase* GetShooterHitSound();
	#pragma region
};
