// Copyrighted Jacob Jones 2026

#pragma region Preprocessor Directives
#pragma region Custom Includes
#include "FPSCharacter.h"
#include "FPSPlayerState.h"
#include "FPSGameMode.h"
#include "Components/FPSCharacterMovementComponent.h"
#include "UI/HUD/HealthBar.h"
#include "ShooterWeapon.h"//
#include "Weapons/FirstPerson/FirstPersonWeapon.h"
#include "Weapons/AmmoComponent.h"
#include "Weapons/IWeaponHolder.h"
#include "Abilities/AbilityDefinition.h"
#include "Abilities/Weapons/GA_PrimaryFire.h"
#include "Abilities/Movement/OmniSlideAbility.h"
#pragma endregion

#pragma region Unreal Includes
#include "Abilities/GameplayAbility.h"
#include "GameplayTagContainer.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/CharacterMovementComponent.h"
#pragma endregion

#pragma region Components
#include "EnhancedInputComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/PawnNoiseEmitterComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/SceneComponent.h"
#include "PhysicsEngine/PhysicalAnimationComponent.h"
#pragma endregion
#pragma endregion

// Constructor
AFPSCharacter::AFPSCharacter(
	const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFPSCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	#pragma region Construct Components
	#pragma region Construct Camera
	/* Spring Arm */
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->TargetArmLength = 0.0f;
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->bDoCollisionTest = false;

	/* FP Camera */
	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	FirstPersonCamera->bUsePawnControlRotation = false;

	FPWeaponOffset = CreateDefaultSubobject<USceneComponent>(TEXT("FPWeaponOffset"));
	FPWeaponOffset->SetupAttachment(FirstPersonCamera);
	#pragma endregion

	/* Health Bar */
	HealthWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthWidget"));
	HealthWidget->SetupAttachment(GetCapsuleComponent());

	// Create Noise Emitter
	PawnNoiseEmitter = CreateDefaultSubobject<UPawnNoiseEmitterComponent>(TEXT("PawnNoiseEmitter"));

	PhysicalAnimationComponent = CreateDefaultSubobject<UPhysicalAnimationComponent>(TEXT("PhysicalAnimationComponent"));
	#pragma endregion

	bReplicates = true;
	NetUpdateFrequency = 100.0f;
	MinNetUpdateFrequency = 30.0f;
}

void AFPSCharacter::BeginPlay()
{
	Super::BeginPlay();

	#pragma region Initialize Physical Animation Component

	PhysicalAnimationComponent->SetSkeletalMeshComponent(GetMesh());

	#pragma region Upper Body
	const FName UpperBodyStartBone = TEXT("Spine_01");
	const FName UpperBodyProfile = TEXT("UpperBody");

	// Apply the profile to Spine_01 and its descendants.
	PhysicalAnimationComponent->ApplyPhysicalAnimationProfileBelow(
		UpperBodyStartBone,
		UpperBodyProfile,
		true,
		false
	);

	// Enable physics simulation for those bodies.
	GetMesh()->SetAllBodiesBelowSimulatePhysics(
		UpperBodyStartBone,
		true,
		true
	);
	#pragma endregion

	if (bSimulateLowerBody)
	{
		#pragma region Lower Body
		const FName LowerBodyProfile = TEXT("LowerBody");

		const FName LeftLegStartBone = TEXT("L_Leg_01");
		const FName RightLegStartBone = TEXT("R_Leg_01");

		// Apply physical animation to the left leg.
		PhysicalAnimationComponent->ApplyPhysicalAnimationProfileBelow(
			LeftLegStartBone,
			LowerBodyProfile,
			true,
			false
		);

		// Apply physical animation to the right leg.
		PhysicalAnimationComponent->ApplyPhysicalAnimationProfileBelow(
			RightLegStartBone,
			LowerBodyProfile,
			true,
			false
		);

		// Enable simulation on both leg chains.
		GetMesh()->SetAllBodiesBelowSimulatePhysics(
			LeftLegStartBone,
			true,
			true
		);

		GetMesh()->SetAllBodiesBelowSimulatePhysics(
			RightLegStartBone,
			true,
			true
		);
	#pragma endregion
	}

	#pragma endregion

	DynamicRadialBlurPPM = UMaterialInstanceDynamic::Create(RadialBlurPPM, this);

	UpdateBlurPostProcessWeight(0.0f);

	InitializeSensePostProcess();

	// Populate Mesh Dynamic Materials
	const int32 NumMaterials = GetMesh()->GetNumMaterials();
	MeshDynamicMaterials.Empty(NumMaterials);

	for (int32 i = 0; i < NumMaterials; ++i)
	{
		if (UMaterialInstanceDynamic* DynMat = GetMesh()->CreateAndSetMaterialInstanceDynamic(i))
		{
			MeshDynamicMaterials.Add(DynMat);
		}
	}

	// Only the owning client needs the spring arm rotational lag.
	if (!IsLocallyControlled())
	{
		SpringArm->bEnableCameraRotationLag = false;
		SpringArm->bEnableCameraLag = false;
	}
}

void AFPSCharacter::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	ReleasePhysicalAnimation();

	Super::EndPlay(EndPlayReason);
}

void AFPSCharacter::ReleasePhysicalAnimation()
{
	if (PhysicalAnimationComponent)
	{
		PhysicalAnimationComponent->DestroyComponent();
		// Need to call ConditionalBeginDestroy() or else clients have a crash when undergoing seamless travel.
		PhysicalAnimationComponent->ConditionalBeginDestroy();
		PhysicalAnimationComponent = nullptr;
	}
}

void AFPSCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSCharacter, CurrentWeapon);
	DOREPLIFETIME(AFPSCharacter, PlayerScale);
	DOREPLIFETIME(AFPSCharacter, bCanControl);
}

void AFPSCharacter::PossessedBy(AController* NewController)
{
	// PossessedBy() runs when controller possesses this character.
	Super::PossessedBy(NewController);

	if (!FPSAbilitySystemComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("PossessedBy: Calling InitializeAbilitySystem"));
		InitializeAbilitySystem();
	}

	if (!CurrentWeapon && HasAuthority())
	{
		CreateAndEquipWeapon_Implementation(DefaultWeaponClass);
	}

	BindGunplayAttributeChanges(); //t1
}

#pragma region OnRep Functions
void AFPSCharacter::OnRep_PlayerState()
{
	/* Only runs on clients. */
	Super::OnRep_PlayerState();

	if (!FPSAbilitySystemComponent)
	{
		InitializeAbilitySystem();
	}

	BindGunplayAttributeChanges(); //t1
}

void AFPSCharacter::OnRep_CurrentWeapon()
{
	/*UE_LOG(LogTemp, Warning, TEXT("[%s] CurrentWeapon replicated: %s"),
		HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
		CurrentWeapon ? *CurrentWeapon->GetName() : TEXT("NULL"));*/

	// Server does this in CreateAndEquipWeapon instead of here.
	SpawnFirstPersonWeapon();

	SyncGunplayAttributes(); //t1
}

#pragma endregion

#pragma region Input Actions
void AFPSCharacter::Look(const FInputActionValue& Value)
{
	if (!bCanControl)
	{
		return;
	}

	FVector2D LookVector = Value.Get<FVector2D>() * 1.0f; // Replace the constant float with look sensitivity when that value has a home.

	// only route inputs if the character is not dead
	if (!bIsDead)
	{
		AddControllerYawInput(LookVector.X);

		AddControllerPitchInput(-LookVector.Y);
	}
}

void AFPSCharacter::Move(const FInputActionValue& Value)
{
	if (!bCanControl)
	{
		return;
	}

	FVector2D MovementVector = Value.Get<FVector2D>();

	if (!bIsDead)
	{
		const FRotator YawRotation(0, GetControlRotation().Yaw, 0);

		const FVector ForwardDirection = YawRotation.Vector();
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, MovementVector.Y);

		AddMovementInput(RightDirection, MovementVector.X);
	}
}

void AFPSCharacter::JumpStart()
{
	if (!bCanControl || bIsDead || !FPSAbilitySystemComponent)
	{
		return;
	}

	// Buffer the jump
	if (!GetCharacterMovement()->IsMovingOnGround() && !(Cast<UFPSCharacterMovementComponent>(GetCharacterMovement())->IsSliding()))
	{
		bHasBufferedJump = true;
		JumpBufferExpireTime = GetWorld()->GetTimeSeconds() + JumpBufferDuration;
		return;
	}

	const bool bActivated = FPSAbilitySystemComponent->TryActivateAbility(JumpAbilityHandle);
}

void AFPSCharacter::JumpEnd()
{
	if (!bCanControl)
	{
		return;
	}

	if (!bIsDead)
	{
		FPSAbilitySystemComponent->CancelAbilityHandle(JumpAbilityHandle);
	}
}

#pragma region Weapon Input Handling
void AFPSCharacter::PrimaryFire()
{
	if (!FPSAbilitySystemComponent)
	{
		return;
	}

	// Cannot activate if PrimaryFire is already active.
	FGameplayAbilitySpec* Spec = FPSAbilitySystemComponent->FindAbilitySpecFromHandle(PrimaryFireAbilityHandle);
	if (Spec && Spec->IsActive())
	{
		return;
	}

	// Character must be alive to activate
	if (!bIsDead)
	{
		//FPSAbilitySystemComponent->TryActivateAbilitiesByTag(FGameplayTagContainer(FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Movement.Jump"))));
		//GEngine->AddOnScreenDebugMessage(-1, 20.0f, FColor::Yellow, FString::Printf(TEXT("%s cached Primary Fire Handle: %s"), *GetName(), JumpAbilityHandle.IsValid() ? TEXT("true") : TEXT("false")));

		bool bActivated = FPSAbilitySystemComponent->TryActivateAbility(PrimaryFireAbilityHandle);

		//GEngine->AddOnScreenDebugMessage(-1, 20.0f, FColor::Yellow, FString::Printf(TEXT("Did primary fire activate: %s"), bActivated ? TEXT("true") : TEXT("false")));
	}
}

void AFPSCharacter::PrimaryFireTriggered()
{
	PrimaryFire();
}

void AFPSCharacter::PrimaryFireCompleted()
{
	if (!FPSAbilitySystemComponent){ return; }

	FGameplayAbilitySpec* Spec = FPSAbilitySystemComponent->FindAbilitySpecFromHandle(PrimaryFireAbilityHandle);

	if (!Spec || !Spec->IsActive()){ return; }

	UGA_PrimaryFire* PrimaryFireAbility = Cast<UGA_PrimaryFire>(Spec->GetPrimaryInstance());

	if (!PrimaryFireAbility){ return; }

	PrimaryFireAbility->StopFiring();
}

#pragma endregion

void AFPSCharacter::ShiftInput()
{
	if (!bCanControl)
	{
		return;
	}

	if (FPSAbilitySystemComponent)
	{
		const FGameplayTag SlideTag = FGameplayTag::RequestGameplayTag(FName("GameplayAbility.Movement.OmniSlide"));

		for (const FGameplayAbilitySpec& Spec :
			FPSAbilitySystemComponent->GetActivatableAbilities())
		{
			if (!Spec.Ability)
			{
				continue;
			}
		}

		FGameplayTagContainer AbilityTags;
		AbilityTags.AddTag(SlideTag);

		FPSAbilitySystemComponent->TryActivateAbilitiesByTag(AbilityTags, true);
	}
}

void AFPSCharacter::ShiftInputCompleted()
{
	if (!bCanControl)
	{
		return;
	}
}
#pragma endregion

#pragma region Control
void AFPSCharacter::SetCanControl(bool bNewCanControl)
{
	if (!HasAuthority())
	{
		return;
	}

	bCanControl = bNewCanControl;

	OnRep_CanControl();
}

void AFPSCharacter::OnRep_CanControl()
{
	if (bCanControl)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	else
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
}
#pragma endregion

#pragma region Weapon

#pragma region IWeaponHolder
void AFPSCharacter::CreateAndEquipWeapon_Implementation(TSubclassOf<AProjectileWeapon> WeaponClass)
{
	/** This function only ever calls on the server. */

	AProjectileWeapon* Weapon = GetWorld()->SpawnActor<AProjectileWeapon>(WeaponClass);

	// Validate the weapon actually spawned.
	if (!Weapon)
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to spawn weapon"));
		return;
	}

	FAttachmentTransformRules AttachmentRules(
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::SnapToTarget,
		EAttachmentRule::KeepRelative,
		true
	);

	Weapon->SetOwner(this);
	Weapon->SetInstigator(this);
	CurrentWeapon = Weapon;
	CurrentWeapon->AttachToComponent(GetMesh(), AttachmentRules, ThirdPersonWeaponSocket);

	SyncGunplayAttributes(); // t1

	/** Clients do this on OnRep_CurrentWeapon instead of here. */
	SpawnFirstPersonWeapon();
}

void AFPSCharacter::SpawnFirstPersonWeapon()
{
	FirstPersonWeapon = GetWorld()->SpawnActor<AFirstPersonWeapon>(DefaultFPWeaponClass);

	if (FirstPersonWeapon)
	{
		FAttachmentTransformRules AttachmentRules(
			EAttachmentRule::SnapToTarget, 
			EAttachmentRule::SnapToTarget, 
			EAttachmentRule::KeepRelative, 
			true                           
		);

		FirstPersonWeapon->SetOwner(this);
		FirstPersonWeapon->SetInstigator(this);
		FirstPersonWeapon->AttachToComponent(FPWeaponOffset, AttachmentRules);

		if (CurrentWeapon)
		{
			FirstPersonWeapon->BindToWeapon(CurrentWeapon);
		}
		else { UE_LOG(LogTemp, Error, TEXT("Failed to BindToWeapon() because either FirstPersonWeapon or CurrentWeapon is null.")) }
	}
}

AProjectileWeapon* AFPSCharacter::GetEquippedWeapon_Implementation() const
{
	return CurrentWeapon;
}

AFirstPersonWeapon* AFPSCharacter::GetCosmeticWeapon_Implementation() const
{
	return FirstPersonWeapon;
}
#pragma endregion

#pragma endregion

#pragma region FPS Ability System Component

UAbilitySystemComponent* AFPSCharacter::GetAbilitySystemComponent() const
{
	// Return the Ability System Component on the FPSPlayerState.
	AFPSPlayerState* FPSPlayerState = Cast<AFPSPlayerState>(GetPlayerState());

	if (!FPSPlayerState)
	{
		return nullptr;
	}

	return FPSPlayerState->FPSAbilitySystemComponent;
}

void AFPSCharacter::InitializeAbilitySystem()
{
	/*
		Only runs when FPSPlayerState is guarenteed to exist. (Server->PossessedBy() | Client->OnRep_PlayerState()
		Handles initialization of the FPSAbilitySystemComponent, which is owned by the FPSPlayerState.
	*/

	AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();

	if (FPSPlayerState)
	{
		FPSAbilitySystemComponent = FPSPlayerState->FPSAbilitySystemComponent;

		if (FPSAbilitySystemComponent)
		{
			#pragma region Get Network Role String
			ENetRole LocalRole = GetLocalRole();
			FString RoleString = TEXT("Unknown");

			switch (LocalRole)
			{
			case ROLE_Authority:
				RoleString = (GetWorld()->IsNetMode(NM_Client)) ? TEXT("Server (Autonomous)") : TEXT("Server (Authority)");
				break;
			case ROLE_AutonomousProxy:
				RoleString = TEXT("Client (Autonomous Proxy)");
				break;
			case ROLE_SimulatedProxy:
				RoleString = TEXT("Client (Simulated Proxy)");
				break;
			case ROLE_None:
				RoleString = TEXT("None");
				break;
			}
			#pragma endregion

			// Initialize local actor info for the ASC.
			FPSAbilitySystemComponent->InitAbilityActorInfo(FPSPlayerState, this);

			// Bind OnAbilitySpecRecieved to HandleAbilityGranted().
			FPSAbilitySystemComponent->OnAbilitySpecRecieved.AddUObject(this, &AFPSCharacter::HandleAbilityGranted);

			// Initialize Attribute Set Pointers
			VitalityAttributes = FPSAbilitySystemComponent->GetSet<UVitalityAttributeSet>();
			MovementAttributes = FPSAbilitySystemComponent->GetSet<UMovementAttributeSet>();
			GunplayAttributes = FPSAbilitySystemComponent->GetSet<UGunplayAttributeSet>();
			BindAttributeSetDelegates();

			// Restore gameplay attributes (must be called after InitAbilityActorInfo())
			if (FPSPlayerState->HasAuthority())
			{
				FPSPlayerState->RestorePlayerBuildsAfterTravel();
			}

			// Syncronize current attributes.
			SyncAttributes();

			// Server grants default abilities to character.
			if (GetLocalRole() == ROLE_Authority)
			{
				GiveDefaultAbilities();
			}
			else
			{
				for (const FGameplayAbilitySpec& Spec : FPSAbilitySystemComponent->GetActivatableAbilities())
				{
					TryCacheAbilitySpecHandle(Spec);
				}
			}
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("IAS FAILED: No PlayerState"));
		return;
	}
}

void AFPSCharacter::GiveDefaultAbilities()
{
	// Execute ONLY on the server and if the ASC is valid, just in case.
	if (GetLocalRole() != ROLE_Authority || !FPSAbilitySystemComponent)
	{
		return;
	}

	// Iterate through all default abilities assigned, and grant them to the character.
	for (TSubclassOf<UGameplayAbility>& AbilityClass : DefaultAbilities)
	{
		if (AbilityClass)
		{
			// Grant the ability
			FGameplayAbilitySpecHandle AbilityHandle = FPSAbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, -1, this));
			const FGameplayAbilitySpec* GrantedSpec = FPSAbilitySystemComponent->FindAbilitySpecFromHandle(AbilityHandle);

			#pragma region Get Network Role String
			ENetRole LocalRole = GetLocalRole();
			FString RoleString = TEXT("Unknown");

			switch (LocalRole)
			{
			case ROLE_Authority:
				RoleString = (GetWorld()->IsNetMode(NM_Client)) ? TEXT("Server (Autonomous)") : TEXT("Server (Authority)");
				break;
			case ROLE_AutonomousProxy:
				RoleString = TEXT("Client (Autonomous Proxy)");
				break;
			case ROLE_SimulatedProxy:
				RoleString = TEXT("Client (Simulated Proxy)");
				break;
			case ROLE_None:
				RoleString = TEXT("None");
				break;
			}
			#pragma endregion
			//GEngine->AddOnScreenDebugMessage(-1, 20.0f, FColor::Yellow, FString::Printf(TEXT("%s Granted Ability: %s"), *RoleString, *GrantedSpec->Ability->GetName()));
			// If the ability is the jump ability, cache it for future use.
			

			if (GrantedSpec)
			{
				// Cache any ability specs that will be constantly used, such as jumping and shooting.
				TryCacheAbilitySpecHandle(*GrantedSpec);
			}
		}
	}

	AFPSPlayerState* PS = Cast<AFPSPlayerState>(GetPlayerState());
	// Iterate through all skills and apply them.
	for (UAbilityDefinition* SkillAsset : DefaultSkills)
	{
		// Ensure the asset pointer itself isn't null and PS is valid
		if (!SkillAsset || !PS) { continue; }

		if (!PS->AccruedAbilities.Contains(SkillAsset->AbilityTag))
		{
			PS->Server_AddAccruedAbility(SkillAsset->AbilityTag);
		}
	}
}

void AFPSCharacter::HandleAbilityGranted(const FGameplayAbilitySpec& Spec)
{
	/*
		This function listens to FPSAbilitySystemComponent::OnAbilityGranted() delegate. Only runs on the server.
	*/
	#pragma region Get Network Role String
	ENetRole LocalRole = GetLocalRole();
	FString RoleString = TEXT("Unknown");

	switch (LocalRole)
	{
	case ROLE_Authority:
		RoleString = (GetWorld()->IsNetMode(NM_Client)) ? TEXT("Server (Autonomous)") : TEXT("Server (Authority)");
		break;
	case ROLE_AutonomousProxy:
		RoleString = TEXT("Client (Autonomous Proxy)");
		break;
	case ROLE_SimulatedProxy:
		RoleString = TEXT("Client (Simulated Proxy)");
		break;
	case ROLE_None:
		RoleString = TEXT("None");
		break;
	}
	#pragma endregion
	//GEngine->AddOnScreenDebugMessage(-1, 20.0f, FColor::Yellow, FString::Printf(TEXT("%s Trying to handle a granted ability: %s"), *RoleString, *(Spec.Ability->GetName())));
	
	TryCacheAbilitySpecHandle(Spec);
}

void AFPSCharacter::TryCacheAbilitySpecHandle(const FGameplayAbilitySpec& Spec)
{
	/* Contains all logic for testing handles for specific actions and caching them. */
	if (Spec.Ability && Spec.Ability->AbilityTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Movement.Jump"))))
	{
		
		FString AbilityName = Spec.Ability->GetName();
		FString AbilityClassName = Spec.Ability->GetClass()->GetName();

		JumpAbilityHandle = Spec.Handle;
		
		const FGameplayAbilitySpec* CachedSpec = FPSAbilitySystemComponent->FindAbilitySpecFromHandle(JumpAbilityHandle);
	}
	else if (Spec.Ability && Spec.Ability->AbilityTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Weapon.PrimaryFire"))))
	{

		FString AbilityName = Spec.Ability->GetName();
		FString AbilityClassName = Spec.Ability->GetClass()->GetName();

		PrimaryFireAbilityHandle = Spec.Handle;

		const FGameplayAbilitySpec* CachedSpec = FPSAbilitySystemComponent->FindAbilitySpecFromHandle(PrimaryFireAbilityHandle);
	}
	else if (Spec.Ability && Spec.Ability->AbilityTags.HasTag(FGameplayTag::RequestGameplayTag(TEXT("GameplayAbility.Utility.Sense"))))
	{

		FString AbilityName = Spec.Ability->GetName();
		FString AbilityClassName = Spec.Ability->GetClass()->GetName();

		SenseAbilityHandle = Spec.Handle;

		const FGameplayAbilitySpec* CachedSpec = FPSAbilitySystemComponent->FindAbilitySpecFromHandle(SenseAbilityHandle);
	}
}
#pragma endregion

#pragma region Abilities

#pragma region Bullet Jump
void AFPSCharacter::ConsumeBulletJump()
{
	BulletJumps = FMath::Max(0, BulletJumps - 1);
}

void AFPSCharacter::RefreshBulletJumps(int32 Amount)
{
	BulletJumps = FMath::Min(MaxBulletJumps, BulletJumps + Amount);
}

int32 AFPSCharacter::GetBulletJumpsRemaining()
{
	return BulletJumps;
}
#pragma endregion

#pragma region Omnidirectional Slide
void AFPSCharacter::RequestSlide()
{
	UFPSCharacterMovementComponent* MoveComp = Cast<UFPSCharacterMovementComponent>(GetCharacterMovement());

	if (!MoveComp || MoveComp->IsSliding())
	{
		return;
	}

	FVector Direction = GetLastMovementInputVector().GetSafeNormal2D();

	if (Direction.IsNearlyZero())
	{
		Direction = GetVelocity().GetSafeNormal2D();
	}

	if (Direction.IsNearlyZero())
	{
		Direction = GetActorForwardVector().GetSafeNormal2D();
	}

	MoveComp->RequestSlide(Direction);
}

void AFPSCharacter::PlaySlideFX_Implementation()
{
	// Timeline in BP.
}

void AFPSCharacter::BeginSlide_Implementation()
{
	// For BP camera effects.
}

void AFPSCharacter::EndSlide_Implementation()
{
	// For BP camera effects.
}
#pragma endregion

#pragma region Sense
void AFPSCharacter::InitializeSensePostProcess()
{
	if (!SensePPM || !FirstPersonCamera)
	{
		return;
	}

	DynamicSensePPM = UMaterialInstanceDynamic::Create(SensePPM, this);

	if (DynamicSensePPM)
	{
		DynamicSensePPM->SetScalarParameterValue(TEXT("SillouetteAlpha"), 0.0f);
		FirstPersonCamera->AddOrUpdateBlendable(DynamicSensePPM, 1.0f);
	}
}

void AFPSCharacter::UpdateSensePostProcessWeight(float NewWeight)
{
	if (!DynamicSensePPM)
	{
		return;
	}

	DynamicSensePPM->SetScalarParameterValue(TEXT("SillouetteAlpha"), FMath::Clamp(NewWeight, 0.0f, 1.0f));
}

void AFPSCharacter::TryActivateSense()
{
	UE_LOG(LogTemp, Log, TEXT("Character TryActivateSense()"));
	bool bActivated = FPSAbilitySystemComponent->TryActivateAbility(SenseAbilityHandle);
}

void AFPSCharacter::SetSenseHighlightEnabled(bool bEnabled)
{
	constexpr int32 SenseStencilValue = 1;

	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		CharacterMesh->SetRenderCustomDepth(bEnabled);
		CharacterMesh->SetCustomDepthStencilValue(bEnabled ? SenseStencilValue : 0);
	}

	if (CurrentWeapon && CurrentWeapon->Mesh)
	{
		CurrentWeapon->Mesh->SetRenderCustomDepth(bEnabled);
		CurrentWeapon->Mesh->SetCustomDepthStencilValue(bEnabled ? SenseStencilValue : 0);
	}
}
#pragma endregion
#pragma endregion

#pragma region Camera
void AFPSCharacter::UpdateBlurPostProcessWeight(float NewWeight)
{
	if (!FirstPersonCamera || !DynamicRadialBlurPPM)
	{
		return;
	}

	// Clamp weight between 0.0 (inactive) and 1.0 (fully active)
	float ClampedWeight = FMath::Clamp(NewWeight, 0.0f, 1.0f);

	FirstPersonCamera->AddOrUpdateBlendable(
		DynamicRadialBlurPPM,
		ClampedWeight
	);
}
#pragma endregion

#pragma region Visual
void AFPSCharacter::Multicast_PlayHurtFX_Implementation()
{
	PlayHurtFresnelTimeline();
}

void AFPSCharacter::PlayHurtFresnelTimeline_Implementation()
{
	// Timeline in BP that affects Fresnel parameters on character mesh materials.
}
#pragma endregion

void AFPSCharacter::Die()
{
	if (bIsDead)
	{
		return;
	}

	// Stop character movement
	GetCharacterMovement()->StopMovementImmediately();
	bIsDead = true;
	bCanControl = false;

	// Inform GameMode that this player has died.
	if (HasAuthority())
	{
		AFPSGameMode* FPSGameMode = Cast<AFPSGameMode>(GetWorld()->GetAuthGameMode());

		if (FPSGameMode)
		{
			FPSGameMode->OnPlayerDefeated(Cast<APlayerController>(GetController()));
		}
	}

	// VFX / Animation stuff here
}

void AFPSCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	BulletJumps = MaxBulletJumps;

	if (bHasBufferedJump)
	{
		GetWorldTimerManager().SetTimerForNextTick(
			this,
			&AFPSCharacter::TryConsumeBufferedJump
		);
	}
}

void AFPSCharacter::TryConsumeBufferedJump()
{
	if (!bHasBufferedJump)
	{
		return;
	}

	if (GetWorld()->GetTimeSeconds() > JumpBufferExpireTime)
	{
		bHasBufferedJump = false;
		return;
	}

	if (!bCanControl || bIsDead || !FPSAbilitySystemComponent)
	{
		bHasBufferedJump = false;
		return;
	}

	if (!GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}

	bHasBufferedJump = false;

	FPSAbilitySystemComponent->TryActivateAbility(JumpAbilityHandle);
}

// Multicast RPC called from server when server knows damage is taken. Used for predictions.
void AFPSCharacter::MulticastDamageTaken_Implementation(float Damage)
{
	UE_LOG(LogTemp, Warning,
		TEXT("[%s] MULTICAST | PredictedHealth: %f | AttributeHealth: %f | MaxHealth: %f | Damage: %f"),
		HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
		PredictedHealth,
		VitalityAttributes->GetHealth(),
		VitalityAttributes->GetMaxHealth(),
		Damage);

	if (GetLocalRole() != ROLE_Authority)
	{
		// World-Space Health Widget
		if (auto* Widget = Cast<UHealthBar>(HealthWidget->GetUserWidgetObject()))
		{
			Widget->UpdateHealthBar(FMath::Clamp(PredictedHealth - Damage, 0.0f, TNumericLimits<float>::Max()), VitalityAttributes->GetMaxHealth());
		}

		// Local player HUD widget.
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (AFPSHudController* HUD = Cast<AFPSHudController>(PC->GetHUD()))
			{
				HUD->UpdateHealthHUD(FMath::Clamp(PredictedHealth - Damage, 0.0f, TNumericLimits<float>::Max()), VitalityAttributes->GetMaxHealth());
			}
		}

		PredictedHealth = FMath::Clamp(PredictedHealth - Damage, 0.0f, TNumericLimits<float>::Max());
	}
}

#pragma region Sync Attributes

/* Attributes are synced upon AbilityDefinitionHelper::Load() completion callback in FPSPlayerState.cpp. */
void AFPSCharacter::SyncAttributes()
{
	SyncMovementAttributes();
	SyncVitalityAttributes();
	SyncGunplayAttributes();


	// TO DO: Update this to match Attribute associated with max bullet jumps. Eventaullly, strip out the need for a MaxBulletJumps member of this class.
	BulletJumps = MaxBulletJumps;
}

void AFPSCharacter::SyncMovementAttributes()
{
	UE_LOG(LogTemp, Warning,
		TEXT("=== TRAVEL: SyncMovementAttributes === MaxSpeed: %f"),
		MovementAttributes->GetMaxSpeed());

	GetCharacterMovement()->MaxWalkSpeed = MovementAttributes->GetMaxSpeed();
	UE_LOG(LogTemp, Log, TEXT("[%s] - [%s]: SpeedTest: SyncMovementAttributes: New speed is [%f]. MovementAttributes is: [%f]"), (HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT")), *GetNameSafe(this), GetCharacterMovement()->MaxWalkSpeed, MovementAttributes->GetMaxSpeed());
	GetCharacterMovement()->JumpZVelocity = MovementAttributes->GetJumpStrength();
	JumpMaxCount = MovementAttributes->GetJumpCount();
	GetCharacterMovement()->GravityScale = MovementAttributes->GetGravityScale();
	GetCharacterMovement()->CrouchedHalfHeight = MovementAttributes->GetCrouchedHalfHeight();
}

void AFPSCharacter::SyncVitalityAttributes()
{
	UE_LOG(LogTemp, Warning,
		TEXT("=== TRAVEL: SyncVitalityAttributes === MaxHealth: %f"),
		VitalityAttributes->GetMaxHealth());

	// Initialize Predicted Health
	PredictedHealth = VitalityAttributes->GetHealth();

	// Body size
	//SetActorScale3D(FVector(VitalityAttributes->GetBodySize(), VitalityAttributes->GetBodySize(), VitalityAttributes->GetBodySize()));
	Server_UpdatePlayerScale();

	// Local player HUD widget.
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AFPSHudController* HUD = Cast<AFPSHudController>(PC->GetHUD()))
		{
			// NOTE: Server will never be able to get access to clients HUD.
			HUD->UpdateHealthHUD(VitalityAttributes->GetMaxHealth(), VitalityAttributes->GetMaxHealth());
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("=== TRAVEL: SyncVitalityAttributes === PLAYER HUD NOT FOUND"));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("=== TRAVEL: SyncVitalityAttributes === PLAYER CONTROLLER NOT FOUND"));
	}
}

void AFPSCharacter::SyncGunplayAttributes()
{
	// Sync GunplayAttributes
	if (CurrentWeapon)
	{
		CurrentWeapon->SyncGunplayAttributes();
	}
}

#pragma region Sync Attributes That Are Copied Instead of Read
void AFPSCharacter::BindGunplayAttributeChanges()
{
	const AFPSPlayerState* FPSPlayerState = GetPlayerState<AFPSPlayerState>();
	if (!FPSPlayerState)
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem = FPSPlayerState->GetAbilitySystemComponent();

	for (const FGameplayAttribute& Attribute : { UGunplayAttributeSet::GetClipCapacityAttribute(), UGunplayAttributeSet::GetBulletRegenAttribute() })
	{
		FOnGameplayAttributeValueChange& ChangeDelegate = AbilitySystem->GetGameplayAttributeValueChangeDelegate(Attribute);
		ChangeDelegate.RemoveAll(this); // Avoids binding twice
		ChangeDelegate.AddUObject(this, &AFPSCharacter::HandleGunplayAttributeChanged);
	}
}

void AFPSCharacter::HandleGunplayAttributeChanged(const FOnAttributeChangeData& ChangeData)
{
	SyncGunplayAttributes();
}
#pragma endregion

#pragma region Player Scale
void AFPSCharacter::Server_UpdatePlayerScale_Implementation()
{
	UE_LOG(LogTemp, Log, TEXT("ScaleLog: [%s] | [%f]"), GetLocalRole() == ROLE_Authority ? TEXT("SERVER") : TEXT("CLIENT"), VitalityAttributes->GetBodySize());
	// Make sure this gets called on the server.

	// Make sure this only happens once.
	/*if (bPlayerScaleUpdated)
	{
		return;
	}

	bPlayerScaleUpdated = true;*/
	PlayerScale = static_cast<float>(VitalityAttributes->GetBodySize());
	ApplyPlayerScale();
	
	// Later, make this work even when this event is called multiple times.
	GetCharacterMovement()->MaxStepHeight = 50.0f * PlayerScale;
}

void AFPSCharacter::OnRep_PlayerScale()
{
	UE_LOG(LogTemp, Warning,
		TEXT("ScaleLog: CLIENT OnRep_PlayerScale: %f"),
		PlayerScale);

	ApplyPlayerScale();
}

void AFPSCharacter::ApplyPlayerScale()
{
	SetActorScale3D(FVector(PlayerScale, PlayerScale, PlayerScale));

	//if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	//{
	//	// Get absolute default values from Class Default Object (CDO)
	//	AFPSCharacter* DefaultCharacter = Cast<AFPSCharacter>(GetClass()->GetDefaultObject());
	//	UCapsuleComponent* DefaultCapsule = DefaultCharacter ? DefaultCharacter->GetCapsuleComponent() : nullptr;

	//	float BaseRadius = DefaultCapsule ? DefaultCapsule->GetUnscaledCapsuleRadius() : 42.f;
	//	float BaseHalfHeight = DefaultCapsule ? DefaultCapsule->GetUnscaledCapsuleHalfHeight() : 96.f;

	//	float TargetRadius = BaseRadius * PlayerScale;
	//	float TargetHalfHeight = BaseHalfHeight * PlayerScale;

	//	// 1. Set Replicated Capsule Size
	//	Capsule->SetCapsuleSize(TargetRadius, TargetHalfHeight);

	//	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	//	{
	//		// 2. Scale the mesh. The attached actors (weapons/items) 
	//		// will automatically double from 0.4 to 0.8 in world space now.
	//		CharacterMesh->SetRelativeScale3D(FVector(PlayerScale));

	//		// 3. Keep feet firmly on floor
	//		FVector NewRelativeLocation = CharacterMesh->GetRelativeLocation();
	//		NewRelativeLocation.Z = -TargetHalfHeight;
	//		CharacterMesh->SetRelativeLocation(NewRelativeLocation);
	//	}
	//}
}
#pragma endregion
#pragma endregion

#pragma region On Attribute Changed Delegate Functions

void AFPSCharacter::BindAttributeSetDelegates()
{
	// Bind Vitality Health changing with OnHealthChanged(). This is authoritative and only happens when server replicates.
	FPSAbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UVitalityAttributeSet::GetHealthAttribute()).AddUObject(this, &AFPSCharacter::OnHealthChanged);
	FPSAbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UVitalityAttributeSet::GetMaxHealthAttribute()).AddUObject(this, &AFPSCharacter::OnMaxHealthChanged);

	// Bind Movement Attribute Changes
	FPSAbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UMovementAttributeSet::GetMaxSpeedAttribute()).AddUObject(this, &AFPSCharacter::OnMaxSpeedChanged);
}

void AFPSCharacter::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	/*
	  This function is called when the server replicates Health updates.
	  It is authoratative and should be used to correct client predictions.
	*/
	float OldHealth = Data.OldValue;
	float NewHealth = Data.NewValue;
	PredictedHealth = Data.NewValue;
	float DamagedAmount = OldHealth - NewHealth;
	//GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::White, FString::Printf(TEXT("[%s] Take Damage [%f]"), *GetName(), DamagedAmount));

	// Update Health Bar
	if (auto* Widget = Cast<UHealthBar>(HealthWidget->GetUserWidgetObject()))
	{
		Widget->UpdateHealthBar(NewHealth, VitalityAttributes->GetMaxHealth());
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AFPSHudController* HUD = Cast<AFPSHudController>(PC->GetHUD()))
		{
			HUD->UpdateHealthHUD(NewHealth, VitalityAttributes->GetMaxHealth());
		}
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("=== HEALTH BAR UPDATE === Current: %f | Max: %f"),
		NewHealth,
		VitalityAttributes->GetMaxHealth()
	);

	if (NewHealth <= 0.0f)
	{
		Die();
	}
}

void AFPSCharacter::OnMaxHealthChanged(const FOnAttributeChangeData& Data)
{
	float OldMaxHealth = Data.OldValue;
	float NewMaxHealth = Data.NewValue;

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AFPSHudController* HUD = Cast<AFPSHudController>(PC->GetHUD()))
		{
			HUD->UpdateHealthHUD(VitalityAttributes->GetHealth(), NewMaxHealth);
		}
	}
}

void AFPSCharacter::OnMaxSpeedChanged(const FOnAttributeChangeData& Data)
{
	/*
	  This function is called when the server replicates MaxSpeed updates.
	  It is authoratative and should be used to correct client predictions.
	*/

	float OldSpeed = Data.OldValue;
	float NewSpeed = Data.NewValue;

	GetCharacterMovement()->MaxWalkSpeed = NewSpeed;
	UE_LOG(LogTemp, Log, TEXT("[%s] - [%s]: SpeedTest: OnMaxSpeedChanged: New speed is [%f]"), (HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT")), *GetNameSafe(this), GetCharacterMovement()->MaxWalkSpeed);
}

#pragma endregion