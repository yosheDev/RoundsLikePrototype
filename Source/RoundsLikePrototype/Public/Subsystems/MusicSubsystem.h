// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MusicSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

UCLASS()
class ROUNDSLIKEPROTOTYPE_API UMusicSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	
public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<TSoftObjectPtr<USoundBase>> MusicTracks;

	UFUNCTION(BlueprintCallable, Category = "Music", meta = (WorldContext = "WorldContextObject"))
	void PlayRandomMusic(const UObject* WorldContextObject, float FadeSeconds = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "Music", meta = (WorldContext = "WorldContextObject"))
	void PlayMusic(const UObject* WorldContextObject, USoundBase* MusicTrack, float FadeSeconds = 1.0f);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Music")
	int32 GetOrPickTrackIndex(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Music")
	void PlayTrack(const UObject* WorldContextObject, int32 TrackIndex);

	UFUNCTION(BlueprintCallable, Category = "Music")
	void StopMusic(float FadeSeconds = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "Music")
	void UpdateMusicTracks(const UObject* WorldContextObject);

private:
	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicComponent;

	int32 ChosenTrackIndex = INDEX_NONE;
};
