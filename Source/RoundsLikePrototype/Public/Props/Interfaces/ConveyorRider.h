// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ConveyorRider.generated.h"

UINTERFACE(MinimalAPI)
class UConveyorRider : public UInterface
{
	GENERATED_BODY()
};

class ROUNDSLIKEPROTOTYPE_API IConveyorRider
{
	GENERATED_BODY()

public:
	// Called on the server repeatedly while the rider overlaps a belt. MUST be idempotent.
	virtual void SetConveyorVelocity(const FVector& WorldVelocity, const AActor* Source) = 0;
	virtual void ClearConveyorVelocity(const AActor* Source) = 0;
};
