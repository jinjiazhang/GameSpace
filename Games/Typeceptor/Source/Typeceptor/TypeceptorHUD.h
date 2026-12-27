#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Fonts/SlateFontInfo.h"
#include "TypeceptorTypes.h"
#include "TypeceptorHUD.generated.h"

class UTexture2D;
class UFont;
class ATypeceptorGameMode;
class ATypeceptorEnemy;

struct FTypeceptorHudButton
{
	FBox2D Bounds;
	TFunction<void()> OnClicked;
};

UCLASS()
class TYPECEPTOR_API ATypeceptorHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATypeceptorHUD();

	virtual void BeginPlay() override;
	virtual void DrawHUD() override;

	bool HandleMouseClick(const FVector2D& ScreenPos);
	bool HandleViewportTouch(const FVector2D& ViewportPos);
	FVector2D ViewportToCanvasPos(const FVector2D& ViewportPos) const;
	void ToggleVirtualKeyboard();
	void SetVirtualKeyboardEnabled(bool bEnable);
	bool IsVirtualKeyboardEnabled() const { return bVirtualKeyboardEnabled; }

private:
	void DrawTopTelemetryBar(ATypeceptorGameMode* GM, float W, float H);
	void DrawEnemyTargetsAndWarnings(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse);
	void DrawBottomFireControlDeck(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse);
	void DrawVirtualKeyboard(ATypeceptorGameMode* GM, float W, float H, float KeyboardY, float KeyboardH, const FVector2D& MousePos, bool bHasMouse);
	void DrawUpgradeSelectionOverlay(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse);
	void DrawDebriefingOverlay(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse);
	float GetVirtualKeyboardHeight(float W, float H, bool bPortrait) const;

	void RegisterButton(const FBox2D& Bounds, TFunction<void()> Callback);
	void DrawBoxWithBorder(float X, float Y, float Width, float Height, const FLinearColor& FillCol, const FLinearColor& BorderCol, float BorderThickness = 2.0f);
	FSlateFontInfo MakeFont(int32 PointSize, bool bBoldAscii = true) const;
	FVector2D MeasureVectorText(const FString& Text, int32 PointSize, float LetterSpacing = 0.0f, bool bBoldAscii = true) const;
	void DrawVectorText(const FString& Text, float X, float Y, int32 PointSize, const FLinearColor& Col, bool bOutline = true, float LetterSpacing = 0.0f, bool bBoldAscii = true);

	/** Draws a crisp lowercase English word + optional Chinese meaning below it inside a dark high-contrast badge! */
	void DrawWordAndMeaningBadge(
		const FString& EnglishWord,
		const FString& ChineseMeaning,
		int32 MatchedLen,
		float CenterX,
		float CenterY,
		int32 WordPointSize,
		const FLinearColor& AccentCol,
		bool bJammed,
		bool bDrawPlate = true,
		bool bHovered = false,
		FBox2D* OutPlateBounds = nullptr);

	UPROPERTY()
	TObjectPtr<UFont> VectorFontObject;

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

	TArray<FTypeceptorHudButton> FrameButtons;
	float UiScale = 1.0f;
	bool bVirtualKeyboardEnabled = false;
	bool bIsPortraitLayout = false;
	float TopReservedHeight = 104.0f;
	float BottomReservedHeight = 128.0f;
	float SafeTopInset = 16.0f;
	float SafeBottomInset = 14.0f;
	FVector2D LastCanvasSize = FVector2D(1920.0f, 1080.0f);
	FMatrix ViewportToCanvasMatrix = FMatrix::Identity;
	FString LastPressedVirtualKey;
	double LastPressedVirtualKeyTime = -10.0;
};
