// Copyright Jacob Jones 2026

#include "Props/Shockwave.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"

static double GetShockwaveServerTime(const UWorld* World)
{
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

AShockwave::AShockwave()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;
}

void AShockwave::Initialize(const FVector& InOrigin, double InStartServerTime)
{
	Origin = InOrigin;
	StartServerTime = InStartServerTime;
	PreviousRadius = 0.0;
	bInitialized = true;

	SetActorLocation(Origin);
}

void AShockwave::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bInitialized) return;

	const double CurrentTime = GetShockwaveServerTime(GetWorld());
	const double CurrentRadius = FMath::Max(0.0, ExpansionSpeed * (CurrentTime - StartServerTime));

	UpdateShockwaveVisual(static_cast<float>(CurrentRadius), RingThickness);

	// Server client is the only one that can check players and interact with them.
	if (GetNetMode() != NM_Client)
	{
		CheckPlayers(PreviousRadius, CurrentRadius);
	}

	PreviousRadius = CurrentRadius;

	if (CurrentRadius - RingThickness * 0.5 > MaxRadius)
	{
		Destroy();
	}
}

void AShockwave::CheckPlayers(double PreviousRadiusValue, double CurrentRadiusValue)
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState) return;

	const double HalfThickness = RingThickness * 0.5;
	const double InnerEdge = PreviousRadiusValue - HalfThickness;
	const double OuterEdge = CurrentRadiusValue + HalfThickness;
	const double SafeHeight = Origin.Z + WaveHeight;

	for (const APlayerState* PlayerStateEntry : GameState->PlayerArray)
	{
		APawn* Pawn = PlayerStateEntry ? PlayerStateEntry->GetPawn() : nullptr;
		if (!Pawn || AlreadyHitPawns.Contains(Pawn)) continue;

		const FVector PawnLocation = Pawn->GetActorLocation();
		const double DistanceFromOrigin = FVector::Dist2D(PawnLocation, Origin);
		if (DistanceFromOrigin < InnerEdge || DistanceFromOrigin > OuterEdge) continue;

		const double FeetHeight = PawnLocation.Z - Pawn->GetSimpleCollisionHalfHeight();
		if (FeetHeight >= SafeHeight) continue; // jumped over it
		if (FeetHeight < Origin.Z - 15.0f) continue;

		AlreadyHitPawns.Add(Pawn);
		OnPawnHit(Pawn);
	}
}

void AShockwave::OnPawnHit_Implementation(APawn* HitPawn)
{
	UE_LOG(LogTemp, Log, TEXT("Shockwave %s hit %s"), *GetName(), *GetNameSafe(HitPawn));

	if (!DamageEffectClass) return;

	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(HitPawn);
	if (!TargetASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("Shockwave %s hit %s, but no ASC was found on target."), *GetName(), *GetNameSafe(HitPawn));
		return;
	}

	FGameplayEffectContextHandle EffectContext = TargetASC->MakeEffectContext();
	EffectContext.AddSourceObject(this);
	EffectContext.AddInstigator(GetInstigator(), this);

	const FGameplayEffectSpecHandle DamageSpec = TargetASC->MakeOutgoingSpec(DamageEffectClass, 1, EffectContext);
	if (DamageSpec.IsValid())
	{
		TargetASC->ApplyGameplayEffectSpecToSelf(*DamageSpec.Data.Get());
	}
}

