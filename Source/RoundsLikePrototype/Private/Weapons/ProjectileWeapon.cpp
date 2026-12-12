// Copyrighted Jacob Jones 2026

// Preprocessor Directives
#include "Weapons/ProjectileWeapon.h"
#include "Weapons/Projectiles/BulletProjectile.h"
#include "Weapons/Projectiles/ProjectileUtilities.h"
#include "Weapons/Projectiles/ProjectileSpawnData.h"
#include "Abilities/AttributeSets/GunplayAttributeSet.h"
#include "Weapons/AmmoComponent.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "Enums/WeaponFireType.h"
#include "Weapons/FireData.h"
#include "GameplayTagContainer.h"
#include "GameFramework/Character.h"
#include "Camera/CameraShakeBase.h"
#include "Kismet/GameplayStatics.h"
#include "Components/FPSAbilitySystemComponent.h"

AProjectileWeapon::AProjectileWeapon()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
	SetRootComponent(Mesh);

	AmmoComponent = CreateDefaultSubobject<UAmmoComponent>(TEXT("AmmoComponent"));
}

void AProjectileWeapon::SyncGunplayAttributes()
{
	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(GetOwner()))
	{
		UAbilitySystemComponent* ASC = ASI->GetAbilitySystemComponent();

		if (ASC)
		{
			const UGunplayAttributeSet* GunplayAttributes = ASC->GetSet<UGunplayAttributeSet>();

			if (GunplayAttributes)
			{
				/*UE_LOG(LogTemp, Warning,
					TEXT("[%s] AmmoLog: SyncGunplayAttributes Weapon=%s [%p] AmmoComponent=%s Clip=%d Regen=%f"),
					Cast<ACharacter>(GetOwner())->IsLocallyControlled() ? TEXT("SERVER") : TEXT("CLIENT"),
					*GetName(),
					this,
					*GetNameSafe(AmmoComponent),
					static_cast<int32>(GunplayAttributes->GetClipCapacity()),
					static_cast<float>(GunplayAttributes->GetBulletRegen()));*/

				// Round to int because some skills may be multiplying it by floats.
				AmmoComponent->SetClipCapacity(FMath::RoundToInt(static_cast<float>(GunplayAttributes->GetClipCapacity())));
				AmmoComponent->SetAmmoRegen(GunplayAttributes->GetBulletRegen());

				/*UE_LOG(LogTemp, Warning,
					TEXT("[%s] AmmoLog: AFTER SYNC: MaxAmmo=%d"),
					Cast<ACharacter>(GetOwner())->IsLocallyControlled() ? TEXT("SERVER") : TEXT("CLIENT"),
					static_cast<int32>(AmmoComponent->MaxAmmo));*/
			}
		}
	}
}

USkeletalMeshComponent* AProjectileWeapon::GetMesh()
{
	return Mesh;
}

UAmmoComponent* AProjectileWeapon::GetAmmoComponent() const
{
	return AmmoComponent;
}

void AProjectileWeapon::BeginPlay()
{
	Super::BeginPlay();

	Mesh->SetOwnerNoSee(true);

	WeaponStream.Initialize(0);
}

void AProjectileWeapon::PrimaryFire(
	const FGameplayAbilitySpecHandle& AbilityHandle, 
	const FGameplayAbilityActivationInfo& ActivationInfo, 
	FProjectileSpawnData& SpawnData,
	const FFireData& FireData)
{
	// Clear any active burst if the player manages to fire again mid-burst
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(BurstTimerHandle);
		UE_LOG(LogTemp, Log, TEXT("Burst Fire Timer Cancelled by PrimaryFire() called."));
	}
	CurrentBurstCount = 0;

	// Cache variables so burst timer loop can access them
	CachedAbilityHandle = AbilityHandle;
	CachedActivationInfo = ActivationInfo;
	CachedSpawnData = SpawnData;
	CachedFireData = FireData;
	
	// Fire initial burst shot.
	ExecuteBurstShot();

	// Schedule remaining burst shots.
	if (CachedFireData.FireBurstAmount > 1 && GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("FireLog: BEFORE SetTimer | Interval=%f | BurstAmount=%d"), CachedFireData.FireBurstInterval, CachedFireData.FireBurstAmount);

		GetWorld()->GetTimerManager().SetTimer(
			BurstTimerHandle,
			this,
			&AProjectileWeapon::ExecuteBurstShot,
			CachedFireData.FireBurstInterval,
			true
		);

		UE_LOG(LogTemp, Warning, TEXT("FireLog: AFTER SetTimer | Active=%s | Remaining=%f"), GetWorld()->GetTimerManager().IsTimerActive(BurstTimerHandle) ? TEXT("TRUE") : TEXT("FALSE"), GetWorld()->GetTimerManager().GetTimerRemaining(BurstTimerHandle));
	}
}

void AProjectileWeapon::ExecuteBurstShot()
{
	if (!GetWorld()){ return; }

	FString RoleString = GetInstigator()->HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT");
	UE_LOG(LogTemp, Log, TEXT("FireLog: [%s]: ExecuteBurstShot() for Weapon [%s]"), *RoleString, IsValid(GetInstigator()) ? *GetInstigator()->GetName() : TEXT("NULL"));
	UE_LOG(LogTemp, Log, TEXT("FireLog: [%s]: Burst: [%d] Bullets: [%d]"), *RoleString, CachedFireData.FireBurstAmount, CachedFireData.FireBulletAmount);
	if (!GetWorld()) return;

	// Cancel timer if bursts are done already.
	if (CurrentBurstCount >= CachedFireData.FireBurstAmount)
	{
		GetWorld()->GetTimerManager().ClearTimer(BurstTimerHandle);
		return;
	}


	FRotator ForwardRotation = CachedSpawnData.SpawnTransform.Rotator();

	for (int i = 0; i < CachedFireData.FireBulletAmount; ++i)
	{
		// Reset Rotation var to base forward rotation
		FRotator ModifiedRotation = ForwardRotation;

		#pragma region Get Bullet Angle
		if (CachedFireData.FireSpreadXAngle > 0.0f || CachedFireData.FireSpreadZAngle > 0.0f)
		{
			// Pick a random angle around the unit circle
			float RandomAngle = WeaponStream.FRandRange(0.0f, 2.0f * PI);

			// Distribute uniformly across the radius
			float RandomRadius = FMath::Sqrt(WeaponStream.FRand());

			// Calculate elliptical offsets (X-Angle maps to Yaw, Z-Angle maps to Pitch)
			float YawOffset = RandomRadius * CachedFireData.FireSpreadXAngle * FMath::Cos(RandomAngle);
			float PitchOffset = RandomRadius * CachedFireData.FireSpreadZAngle * FMath::Sin(RandomAngle);

			ModifiedRotation.Yaw += YawOffset;
			ModifiedRotation.Pitch += PitchOffset;
		}

		FProjectileSpawnData NewSpawnData = CachedSpawnData;
		NewSpawnData.SpawnTransform.SetRotation(ModifiedRotation.Quaternion());
		#pragma endregion

		SpawnProjectile(CachedAbilityHandle, CachedActivationInfo, NewSpawnData);
	}

	CurrentBurstCount++;
	UE_LOG(LogTemp, Warning, TEXT("FireLog: Burst progress %d / %d"), CurrentBurstCount, CachedFireData.FireBurstAmount);

	if (CurrentBurstCount >= CachedFireData.FireBurstAmount)
	{
		GetWorld()->GetTimerManager().ClearTimer(BurstTimerHandle);

		// Inform ability that BurstFire has completed.
		OnBurstComplete.Broadcast();
		UE_LOG(LogTemp, Log, TEXT("Burst Fire Timer Cancelled by Burst being completed."));
	}
}

void AProjectileWeapon::SpawnProjectile(
	const FGameplayAbilitySpecHandle& AbilityHandle, 
	const FGameplayAbilityActivationInfo& ActivationInfo, 
	const FProjectileSpawnData& SpawnData)
{
	FString RoleString = GetInstigator()->HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT");
	UE_LOG(LogTemp, Log, TEXT("FireLog: [%s]: SpawnProjectile() for Weapon [%s]"), *RoleString, IsValid(GetInstigator()) ? *GetInstigator()->GetName() : TEXT("NULL"));

	// Begin Spawning (Deferred)
	ABulletProjectile* Projectile = GetWorld()->SpawnActorDeferred<ABulletProjectile>(
		ProjectileClass,				// Class
		SpawnData.SpawnTransform,		// Transform
		this,							// Owner
		GetInstigator(),				// Instigator
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);

	if (!Projectile) { return; }

	#pragma region Initialize Projectile Variable Members
	Projectile->bPredictedProjectile = !HasAuthority();
	Projectile->SourceAbilityHandle = AbilityHandle;
	Projectile->SourceActivationInfo = ActivationInfo;
	Projectile->ProjectileGameplayEffect = ProjectileGameplayEffect;
	
	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(GetOwner()))
	{
		UAbilitySystemComponent* ASC = ASI->GetAbilitySystemComponent();

		if (ASC)
		{
			// Create Data Struct. Stores fire attributes(spread, recoil, etc.) and bullet attributes as FBulletSpec. 
			FProjectileSpawnData BulletData;
			FBulletSpec BulletSpec = UProjectileUtilities::MakeBulletSpec(Cast<UFPSAbilitySystemComponent>(ASC)); // Utility function creates spec using attributes from the owner's ASC GunplayAttributeSet. 
			BulletData.BulletSpec = BulletSpec;
			BulletData.SpawnTransform = SpawnData.SpawnTransform;

			Projectile->InitializeBulletData(BulletData);

			// Create Context for the GameplayEffect that will be delivered. Assign it to the GameplayEffectSpecHandle on Projectile.
			FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
			Context.AddInstigator(GetInstigator(), Projectile);
			Context.AddSourceObject(Projectile);
			Projectile->GameplayEffectSpec = ASC->MakeOutgoingSpec(ProjectileGameplayEffect, 1, Context);

			AmmoComponent->TryConsumeAmmo();

			#pragma region Primary Fire Cue for VFX + Animation
			//FGameplayEffectContextHandle CueContext = ASC->MakeEffectContext();
			//CueContext.AddInstigator(GetInstigator(), this);
			//CueContext.AddSourceObject(this);

			//// How to make this play on the first person weapon?

			//// Play PrimaryFire Cue
			//if (PrimaryFireCueEffectClass)
			//{
			//	FGameplayEffectSpecHandle CueSpecHandle = ASC->MakeOutgoingSpec(PrimaryFireCueEffectClass, 1.0f, CueContext);
			//	if (CueSpecHandle.IsValid())
			//	{
			//		UE_LOG(LogTemp, Log, TEXT("Cue Test: Applying GameplayEffectSpec to Self."));
			//		// GAS automatically predicts this locally and replicates.
			//		ASC->ApplyGameplayEffectSpecToSelf(*CueSpecHandle.Data.Get());
			//	}
			//}
			#pragma endregion

			#pragma region Gameplay Cue Test
			const FGameplayTag PrimaryFireCueTag = FGameplayTag::RequestGameplayTag(TEXT("GameplayCue.Weapon.PrimaryFire"));
			FGameplayCueParameters CueParameters;

			CueParameters.Instigator = GetInstigator();
			CueParameters.EffectCauser = this;
			CueParameters.SourceObject = this;

			UE_LOG(LogTemp, Warning,
				TEXT("FIRE CUE TEST | Tag Valid: %s | Tag: %s"),
				PrimaryFireCueTag.IsValid() ? TEXT("YES") : TEXT("NO"),
				*PrimaryFireCueTag.ToString());

			ASC->ExecuteGameplayCue(
				PrimaryFireCueTag,
				CueParameters
			);
			#pragma endregion
		}
	}
	#pragma endregion

	// Finish Spawning (Deferred)
	Projectile->FinishSpawning(SpawnData.SpawnTransform);

	OnPrimaryFire.Broadcast();

	// Camera Shake
	PlayPrimaryFireCameraShake(1.0f);

	// SFX
	if (ShootSound)
	{
		UGameplayStatics::SpawnSoundAttached(
			ShootSound,
			GetRootComponent()
		);
	}
}

void AProjectileWeapon::PlayPrimaryFireCameraShake(float ShakeScale)
{
	if (!CameraShakeClass || FMath::IsNaN(ShakeScale)) return;

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn || !OwnerPawn->IsLocallyControlled())
	{
		return;
	}

	if (APlayerController* LocalPC = Cast<APlayerController>(OwnerPawn->GetController()))
	{
		if (LocalPC->PlayerCameraManager)
		{
			// This causes stutter on first shot only?
			LocalPC->PlayerCameraManager->StartCameraShake(CameraShakeClass, FMath::Max(.001f, ShakeScale));
		}
	}
}

#pragma region Utility Functions
bool AProjectileWeapon::CanFire() const
{
	bool bIsProjectileValid = (ProjectileClass && ProjectileGameplayEffect);
	return bIsProjectileValid;
}

FVector AProjectileWeapon::GetProjectileSpawnLocation()
{
	FVector Location = FVector::Zero();

	if (!Mesh || !Mesh->DoesSocketExist(TEXT("ProjectileSpawnSocket")))
	{
		return Mesh ? Mesh->GetComponentTransform().GetLocation() : GetActorLocation();
	}

	Location = Mesh->GetSocketLocation(TEXT("ProjectileSpawnSocket"));

	return Location;
}
#pragma endregion