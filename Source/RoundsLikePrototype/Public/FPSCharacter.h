// Copyrighted Jacob Jones 2026

#pragma once

// Preprocessor directives
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ShooterWeaponHolder.h"//
#include "AbilitySystemInterface.h"
#include "Abilities/GameplayAbility.h"
#include "Abilities/AbilityDefinition.h"
#include "Weapons/ProjectileWeapon.h"
#include "Weapons/IWeaponHolder.h"
#include "Materials/MaterialInterface.h"
#include "FPSCharacter.generated.h"

// Forward declarations
class AFirstPersonWeapon;
class UInputAction;
class UInputComponent;
class UGameplayAbility;
class UVitalityAttributeSet;
class UMovementAttributeSet;
class UGunplayAttributeSet;
class UWidgetComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPhysicalAnimationComponent;

/*
 *  Player character class. Inputs from controller are routed to here and handled.
 *  Manages abilities: Jump, PrimaryFire
 *  Reacts to health attribute changes.
 */

UCLASS(abstract)
class ROUNDSLIKEPROTOTYPE_API AFPSCharacter : public ACharacter, public IAbilitySystemInterface, public IWeaponHolder
{
	GENERATED_BODY()

#pragma region Components
public:
	/** AI Noise emitter component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UPawnNoiseEmitterComponent> PawnNoiseEmitter;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Physical Animation", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPhysicalAnimationComponent> PhysicalAnimationComponent;

protected:

	/** Camera used for the first-person perspective. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<class UCameraComponent> FirstPersonCamera;

	/** Handles camera distance and lag. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<class USpringArmComponent> SpringArm;

	/** The transform origin for the FP Weapon. Child of the FirstPersonCamera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USceneComponent> FPWeaponOffset;

	/** Handles ability activation and replication. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UFPSAbilitySystemComponent> FPSAbilitySystemComponent;

	/** Displays health above Character head for a duration after being damaged or healed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Components")
	UWidgetComponent* HealthWidget;

	UPROPERTY(EditDefaultsOnly, Category = "Components")
	TSubclassOf<UUserWidget> HealthWidgetClass;

#pragma endregion

#pragma region Abilities
protected:
	/** Iterates through and grants default abilities. */
	void GiveDefaultAbilities();

	/** Observes FPSAbilitySystemComponent::OnAbilityGranted(), responds when an ability is granted to this character. */
	void HandleAbilityGranted(const FGameplayAbilitySpec& Spec);

	/** If granted ability is listed in this function, cache it.Only caches frequently used abilities(such as Jump and Shoot.) */
	void TryCacheAbilitySpecHandle(const FGameplayAbilitySpec& Spec);

	/** Array exposed to the Editor to pick default abilities in Blueprint subclass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GAS|Abilities")
	TArray<TSubclassOf<UGameplayAbility>> DefaultAbilities;

	/** Array exposed to the Editor to pick default gameplay effects in Blueprint subclass. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Abilities", meta = (BlueprintBaseOnly = "true"))
	TArray<TObjectPtr<UAbilityDefinition>> DefaultSkills;

private:
	// SpecHandles for caching commonly used abilities to avoid constant lookup. Makes activating them O(1)
	FGameplayAbilitySpecHandle JumpAbilityHandle;
	FGameplayAbilitySpecHandle PrimaryFireAbilityHandle;
	FGameplayAbilitySpecHandle SenseAbilityHandle;

#pragma region Bullet Jump
public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GAS|Abilities|BulletJump")
	int32 MaxBulletJumps = 1;

	UPROPERTY(BlueprintReadWrite, Category = "GAS|Abilities|BulletJump")
	int32 BulletJumps = 0;

	// Decrements bullet jump.
	UFUNCTION()
	void ConsumeBulletJump();

	// Refreshes x amount of bullet jumps.
	void RefreshBulletJumps(int32 Amount);

	int32 GetBulletJumpsRemaining();
#pragma endregion

#pragma region Omnidirectional Slide
public:
	UFUNCTION(BlueprintCallable, Category = "Movement|Slide")
	void RequestSlide();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Movement|Slide")
	void PlaySlideFX();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Movement|Slide")
	void BeginSlide();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Movement|Slide")
	void EndSlide();
#pragma endregion

#pragma region Sense
public:
	UFUNCTION(BlueprintCallable)
	void TryActivateSense();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera|Sense")
	TObjectPtr<UMaterialInterface> SensePPM;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DynamicSensePPM;

	void InitializeSensePostProcess();

	void UpdateSensePostProcessWeight(float NewWeight);

	UFUNCTION(BlueprintCallable)
	void SetSenseHighlightEnabled(bool bEnabled);
#pragma endregion
#pragma endregion

#pragma region Weapons
public:
	/** The default weapon class for this character to use. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapons")
	TSubclassOf<AProjectileWeapon> DefaultWeaponClass;

	/** This characters currently held/equipped weapon. Visible to everyone except the owning client. */
	UPROPERTY(EditAnywhere, Category = "Weapons", ReplicatedUsing = OnRep_CurrentWeapon)
	TObjectPtr<AProjectileWeapon> CurrentWeapon;

	/** The default weapon class for this character to use. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapons")
	TSubclassOf<AFirstPersonWeapon> DefaultFPWeaponClass;

	/** This characters first person weapon mesh. For local cosmetics. Only visible on owning clients. */
	UPROPERTY(EditAnywhere, Category = "Weapons")
	TObjectPtr<AFirstPersonWeapon> FirstPersonWeapon;

	UFUNCTION()
	void OnRep_CurrentWeapon();

protected:

	/** Name of the first person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category = "Weapons")
	FName FirstPersonWeaponSocket = FName("HandGrip_R");

	/** Name of the third person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category = "Weapons")
	FName ThirdPersonWeaponSocket = FName("HandGrip_R");

private:
	void SpawnFirstPersonWeapon();
#pragma region IWeaponHolder
public:
	/** Handles creation and equipping of weapon. */
	virtual void CreateAndEquipWeapon_Implementation(TSubclassOf<AProjectileWeapon> WeaponClass) override;

	/** Returns the currently equipped weapon. */
	virtual AProjectileWeapon* GetEquippedWeapon_Implementation() const override;

	/** Returns the first-person cosmetic weapon. */
	virtual AFirstPersonWeapon* GetCosmeticWeapon_Implementation() const override;
#pragma endregion

#pragma endregion

#pragma region Attributes

protected:
	UPROPERTY()
	TObjectPtr<const UVitalityAttributeSet> VitalityAttributes;

	UPROPERTY()
	TObjectPtr<const UMovementAttributeSet> MovementAttributes;

	UPROPERTY()
	TObjectPtr<const UGunplayAttributeSet> GunplayAttributes;

	// Used for client-side health bar displays. Is corrected anytime actual health is replicated by the server.
	UPROPERTY()
	float PredictedHealth;

public:
	// Update any local variables to be updated if need be for start of match here.
	void SyncAttributes();
protected:
	UFUNCTION()
	void SyncMovementAttributes();
	UFUNCTION()
	void SyncVitalityAttributes();
	UFUNCTION()
	void SyncGunplayAttributes();

	// Handles attributes that are copied instead of read from
	void BindGunplayAttributeChanges();
	void HandleGunplayAttributeChanged(const FOnAttributeChangeData& ChangeData);

	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void OnMaxHealthChanged(const FOnAttributeChangeData& Data);
	void OnMaxSpeedChanged(const FOnAttributeChangeData& Data);
	
	// Called during SyncVitalityAttributes. Scales the player pawn according to attributes.
	UFUNCTION(Server, Reliable)
	void Server_UpdatePlayerScale();

	void ApplyPlayerScale();

	bool bPlayerScaleUpdated = false;

	UPROPERTY(ReplicatedUsing = OnRep_PlayerScale)
	float PlayerScale = 1.0f;

	UFUNCTION()
	void OnRep_PlayerScale();

public:

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastDamageTaken(float Damage);

private:
	void BindAttributeSetDelegates();
#pragma endregion

#pragma region Camera
protected:
	// Post process materail to use for radial screen blur effects.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostProcess")
	UMaterialInterface* RadialBlurPPM;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PostProcess")
	UMaterialInstanceDynamic* DynamicRadialBlurPPM;
public:
	// Call this function at runtime to change the blur weight dynamically.
	UFUNCTION(BlueprintCallable, Category = "PostProcess")
	void UpdateBlurPostProcessWeight(float NewWeight);
#pragma endregion

#pragma region Control
public:
	UPROPERTY(ReplicatedUsing = OnRep_CanControl)
	bool bCanControl = false;

	UFUNCTION()
	void OnRep_CanControl();

	void SetCanControl(bool bNewCanControl);

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement|Jump", meta = (AllowPrivateAccess = "true"))
	float JumpBufferDuration = 0.2f;

	float JumpBufferExpireTime = 0.0f;
	bool bHasBufferedJump = false;

	void TryConsumeBufferedJump();
#pragma endregion

#pragma region Visual
public:
	// If true, simulates the lower body too.
	UPROPERTY(EditAnywhere)
	bool bSimulateLowerBody = false;

	// Mesh Materials dynamic. Used for things like hurt fresnel.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Materials")
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MeshDynamicMaterials;

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayHurtFX();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
	void PlayHurtFresnelTimeline();

	// Destroy/clean up the physical animation component manually. Workaround for it causing client crashes through replication with seamless travel.
	void ReleasePhysicalAnimation();
#pragma endregion

public:
	UPROPERTY(EditAnywhere)
	bool bIsDead;

protected:
	/** Max distance to use for aim traces */
	UPROPERTY(EditAnywhere, Category = "Aim", meta = (ClampMin = 0, ClampMax = 100000, Units = "cm"))
	float MaxAimDistance = 10000.0f;

public:

	AFPSCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void Landed(const FHitResult& Hit) override;

protected:

	virtual void BeginPlay();

	virtual void EndPlay(EEndPlayReason::Type EndPlayReason);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void PossessedBy(AController* NewController) override;

	virtual void OnRep_PlayerState() override;

	/** Handles instantiation of ability system including default abilities and cached ability handles. */
	void InitializeAbilitySystem();

#pragma region Input Functions
public:

	//virtual void Move(Vector2D Value) override;
	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void Look(const FInputActionValue& Value);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void Move(const FInputActionValue& Value);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void JumpStart();

	UFUNCTION(BlueprintCallable, Category = "Input")
	void JumpEnd();

	UFUNCTION(BlueprintCallable, Category = "Input")
	void PrimaryFire();

	UFUNCTION(BlueprintCallable, Category = "Input")
	void PrimaryFireTriggered();

	UFUNCTION(BlueprintCallable, Category = "Input")
	void PrimaryFireCompleted();

	UFUNCTION(BlueprintCallable, Category = "Input")
	void ShiftInput();

	UFUNCTION(BlueprintCallable, Category = "Input")
	void ShiftInputCompleted();
#pragma endregion

protected:

	/** Called when this character's HP is depleted */
	void Die();

	///** Called to allow Blueprint code to react to this character's death */
	//UFUNCTION(BlueprintImplementableEvent, Category = "Shooter", meta = (DisplayName = "On Death"))
	//void BP_OnDeath();

public:
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const;
};
