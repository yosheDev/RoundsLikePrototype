// Copyright Jacob Jones 2026


#include "Subsystems/MusicSubsystem.h"
#include "Components/AudioComponent.h"
#include "FPSGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

void UMusicSubsystem::PlayRandomMusic(const UObject* WorldContextObject, float FadeSeconds)
{
	// This function plays random for each client. If wanting all clients to hear same track use PlayTrack or PlayMusic.

	//UE_LOG(LogTemp, Log, TEXT("PlayRandomMusic: %d tracks"), MusicTracks.Num());

	// Keep the current song going if this is called again after travel
	if (MusicTracks.IsEmpty() || (IsValid(MusicComponent) && MusicComponent->IsPlaying()))
	{
		return;
	}

	UpdateMusicTracks(this);

	const int32 RandomTrackIndex = FMath::RandRange(0, MusicTracks.Num() - 1);
	PlayMusic(WorldContextObject, MusicTracks[RandomTrackIndex].LoadSynchronous(), FadeSeconds);
}

int32 UMusicSubsystem::GetOrPickTrackIndex(const UObject* WorldContextObject)
{
	UpdateMusicTracks(WorldContextObject);

	if (!MusicTracks.IsValidIndex(ChosenTrackIndex) && !MusicTracks.IsEmpty())
	{
		ChosenTrackIndex = FMath::RandRange(0, MusicTracks.Num() - 1);
	}
	return ChosenTrackIndex;
}

void UMusicSubsystem::PlayTrack(const UObject* WorldContextObject, int32 TrackIndex)
{
	UpdateMusicTracks(WorldContextObject);

	if (MusicTracks.IsValidIndex(TrackIndex))
	{
		PlayMusic(WorldContextObject, MusicTracks[TrackIndex].LoadSynchronous());
	}
}

void UMusicSubsystem::PlayMusic(const UObject* WorldContextObject, USoundBase* MusicTrack, float FadeSeconds)
{
	if (!MusicTrack)
	{
		return;
	}

	// Already playing this track, so don't restart it after travel
	if (IsValid(MusicComponent) && MusicComponent->IsPlaying() && MusicComponent->Sound == MusicTrack)
	{
		return;
	}

	StopMusic(FadeSeconds);

	MusicComponent = UGameplayStatics::CreateSound2D(WorldContextObject, MusicTrack, 1.0f, 1.0f, 0.0f, nullptr, true, false);

	if (MusicComponent)
	{
		MusicComponent->FadeIn(FadeSeconds);
	}
}

void UMusicSubsystem::StopMusic(float FadeSeconds)
{
	if (IsValid(MusicComponent))
	{
		MusicComponent->bAutoDestroy = true;
		MusicComponent->FadeOut(FadeSeconds, 0.f);
	}
	MusicComponent = nullptr;
}

void UMusicSubsystem::UpdateMusicTracks(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World || !World->GetGameState())
	{
		return;
	}

	if (const AFPSGameMode* FPSGameMode = World->GetGameState()->GetDefaultGameMode<AFPSGameMode>())
	{
		MusicTracks = FPSGameMode->MusicTracks;
	}
}
