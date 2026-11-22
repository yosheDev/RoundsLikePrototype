// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ArenaMaps.generated.h"

class UWorld;

UCLASS(BlueprintType, Blueprintable)
class ROUNDSLIKEPROTOTYPE_API UArenaMapsDataAsset : public UDataAsset
{
    GENERATED_BODY()

public:

    /** Maps available for random arena selection. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arenas")
    TArray<TSoftObjectPtr<UWorld>> ArenaMaps;

    /** Selects a random valid arena and returns its long package name. */
    bool GetRandomArenaMapPath(FString& OutMapPath) const;
};
