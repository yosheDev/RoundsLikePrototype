// Copyright Jacob Jones 2026

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/MatchInstanceSubsystem.h"
#include "UI/LoadingScreen/TransitionSticker.h"
#include "TransitionLoadingScreen.generated.h"

class UCanvasPanel;
class UTextBlock;


UCLASS()
class ROUNDSLIKEPROTOTYPE_API UTransitionLoadingScreen : public UUserWidget
{
	GENERATED_BODY()
	
protected:
	virtual void NativeConstruct() override;

	virtual void NativeDestruct() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EMatchLoadingScreenType CurrentLoadingType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EMatchLoadingScreenPhase CurrentLoadingPhase;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHasAcknowledgedCurrentPhase;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> MainCanvas;

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen")
	void StartIntro();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen")
	void StartOutro();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen")
	void OnIntroFinished();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen")
	void OnOutroFinished();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loading Screen | Stickers")
	TSubclassOf<UTransitionSticker> StickerWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loading Screen | Stickers")
	float StickerSpawnInterval = 0.025f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loading Screen | Stickers")
	int32 GridColumns = 8;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loading Screen | Stickers")
	int32 GridRows = 6;

public:

	#pragma region Arena Load Transition
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen | Arena Travel")
	void StartArenaTravelIntro();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen | Arena Travel")
	void StartArenaTravelOutro();
	#pragma endregion

	#pragma region Menu Transition
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen | Menu Travel")
	void StartReturningToMenuIntro();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen | Menu Travel")
	void StartReturningToMenuOutro();
	#pragma endregion

	#pragma region Connecting Transition
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen | Connection")
	void StartConnectingIntro();

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Loading Screen | Connection")
	void StartConnectingOutro();
	#pragma endregion

	#pragma region Sticker Functions
private:
	// Shared sticker functionality
	void SetupStickerIntro();
	void SetupStickerOutro();

	struct FStickerPlacement
	{
		FVector2D Position;
		FVector2D Size;
		float Rotation = 0.0f;
	};

	UPROPERTY()
	TArray<TObjectPtr<UTransitionSticker>> SpawnedStickers;

	TArray<FStickerPlacement> StickerPlacements;

	FTimerHandle StickerTimerHandle;

	int32 NextStickerIndex = 0;

	void SpawnNextSticker();
	void RemoveNextSticker();
	#pragma endregion

	
};
