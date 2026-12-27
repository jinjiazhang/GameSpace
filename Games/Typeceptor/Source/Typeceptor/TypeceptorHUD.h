#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TypeceptorTypes.h"
#include "TypeceptorHUD.generated.h"

class UTexture2D;
class ATypeceptorGameMode;
class ATypeceptorEnemy;

UCLASS()
class TYPECEPTOR_API ATypeceptorHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATypeceptorHUD();

	virtual void BeginPlay() override;
	virtual void DrawHUD() override;

private:
	void DrawTopTelemetryBar(ATypeceptorGameMode* GM, float W, float H);
	void DrawEnemyTargetsAndWarnings(ATypeceptorGameMode* GM, float W, float H);
	void DrawBottomFireControlDeck(ATypeceptorGameMode* GM, float W, float H);
	void DrawUpgradeSelectionOverlay(ATypeceptorGameMode* GM, float W, float H);
	void DrawDebriefingOverlay(ATypeceptorGameMode* GM, float W, float H);

	void DrawBoxWithBorder(float X, float Y, float Width, float Height, const FLinearColor& FillCol, const FLinearColor& BorderCol, float BorderThickness = 1.5f);
	void DrawHighlightedWord(const FString& FullWord, int32 MatchedLen, float CenterX, float CenterY, float Scale, const FLinearColor& UnmatchedCol, bool bJammed);
	FVector2D MeasureTextSize(const FString& Text, float Scale) const;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexReticleScan;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexReticleMatch;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexReticleLock;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexReticleHex;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexMissileWarn;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexCenterFcsBar;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexIconFlare;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexIconFocus;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexIconRepair;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexIconSalvo;

	UPROPERTY()
	TMap<FString, TObjectPtr<UTexture2D>> CachedIconMap;
};
