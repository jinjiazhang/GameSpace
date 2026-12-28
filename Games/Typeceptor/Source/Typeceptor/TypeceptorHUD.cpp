#include "TypeceptorHUD.h"
#include "TypeceptorAssets.h"
#include "TypeceptorGameMode.h"
#include "TypeceptorJetPawn.h"
#include "TypeceptorEnemy.h"
#include "TypeceptorWordLibrary.h"
#include "Engine/Canvas.h"
#include "CanvasTypes.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Fonts/FontMeasure.h"

namespace
{
	/**
	 * External HUD smoothing & cockpit VFX state (keeps ATypeceptorHUD UCLASS binary layout 100% unchanged for Live Coding!).
	 */
	struct FKillConfirmBurst
	{
		FVector2D ScreenPos = FVector2D::ZeroVector;
		float Age = 0.0f;
	};

	TMap<TWeakObjectPtr<ATypeceptorEnemy>, FVector2D> GSmoothedPlateCenters;
	TMap<TWeakObjectPtr<ATypeceptorEnemy>, FVector2D> GLastKnownScreenPos;
	TArray<FKillConfirmBurst> GKillBursts;
	double GLastHudTime = 0.0;
	int32 GLastSeenKills = 0;

	bool IsAsciiNumTokenChar(TCHAR Ch)
	{
		return (Ch >= TEXT('0') && Ch <= TEXT('9')) || Ch == TEXT('.') || Ch == TEXT('%') || Ch == TEXT('+');
	}

	TArray<FString> WrapChineseDescription(const FString& Text, int32 MaxCharsPerLine)
	{
		TArray<FString> Lines;
		int32 Cursor = 0;
		const int32 TotalLen = Text.Len();
		while (Cursor < TotalLen)
		{
			int32 Take = FMath::Min(MaxCharsPerLine, TotalLen - Cursor);
			// Never split multi-digit numbers/percentages like "45%" or "2.5" across a line break!
			if (Cursor + Take < TotalLen && IsAsciiNumTokenChar(Text[Cursor + Take - 1]) && IsAsciiNumTokenChar(Text[Cursor + Take]))
			{
				int32 Backstep = Take - 1;
				while (Backstep > 4 && IsAsciiNumTokenChar(Text[Cursor + Backstep - 1]))
				{
					Backstep--;
				}
				if (Backstep > 4)
				{
					Take = Backstep;
				}
			}
			FString Line = Text.Mid(Cursor, Take).TrimStartAndEnd();
			if (!Line.IsEmpty())
			{
				Lines.Add(Line);
			}
			Cursor += Take;
		}
		return Lines;
	}
}

ATypeceptorHUD::ATypeceptorHUD()
{
}

void ATypeceptorHUD::BeginPlay()
{
	Super::BeginPlay();

	GSmoothedPlateCenters.Empty();
	GLastKnownScreenPos.Empty();
	GKillBursts.Empty();
	GLastHudTime = FPlatformTime::Seconds();
	GLastSeenKills = 0;

#if PLATFORM_IOS || PLATFORM_ANDROID
	bVirtualKeyboardEnabled = true;
#else
	bVirtualKeyboardEnabled = false;
#endif

	// Composite Roboto includes RobotoBold for crisp lowercase a-z AND DroidSansFallback for Simplified Chinese!
	VectorFontObject = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	if (!VectorFontObject && GEngine)
	{
		VectorFontObject = GEngine->GetLargeFont();
	}

	TexReticleScan  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/HUD/T_HUD_Reticle_Scanning.T_HUD_Reticle_Scanning"));
	TexReticleMatch = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/HUD/T_HUD_Reticle_Matching.T_HUD_Reticle_Matching"));
	TexReticleLock  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/HUD/T_HUD_Reticle_Locked.T_HUD_Reticle_Locked"));
	TexReticleHex   = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/HUD/T_HUD_Reticle_HeavyHex.T_HUD_Reticle_HeavyHex"));
	TexMissileWarn  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/HUD/T_HUD_Warning_MissileChevron.T_HUD_Warning_MissileChevron"));
	TexCenterFcsBar = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/HUD/T_HUD_CenterFCS_Bar.T_HUD_CenterFCS_Bar"));

	TexIconFlare  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Flare.T_Icon_Skill_Flare"));
	TexIconFocus  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Focus.T_Icon_Skill_Focus"));
	TexIconRepair = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Repair.T_Icon_Skill_Repair"));
	TexIconSalvo  = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Typeceptor/UI/Icons/T_Icon_Skill_Salvo.T_Icon_Skill_Salvo"));

	// Pre-cache all upgrade icons at BeginPlay so opening the Upgrade Overlay has zero LoadObject delay!
	for (const FTypeceptorUpgradeDef& Def : FTypeceptorWordLibrary::GetAllUpgrades())
	{
		if (!Def.IconAssetPath.IsEmpty() && !CachedIconMap.Contains(Def.IconAssetPath))
		{
			if (UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Def.IconAssetPath))
			{
				CachedIconMap.Add(Def.IconAssetPath, Tex);
			}
		}
	}
}

bool ATypeceptorHUD::HandleMouseClick(const FVector2D& ScreenPos)
{
	for (int32 i = FrameButtons.Num() - 1; i >= 0; --i)
	{
		if (FrameButtons[i].Bounds.IsInside(ScreenPos) && FrameButtons[i].OnClicked)
		{
			FrameButtons[i].OnClicked();
			return true;
		}
	}
	return false;
}

FVector2D ATypeceptorHUD::ViewportToCanvasPos(const FVector2D& ViewportPos) const
{
	const FVector LocalPos = ViewportToCanvasMatrix.TransformPosition(FVector(ViewportPos.X, ViewportPos.Y, 0.0f));
	return FVector2D(LocalPos.X, LocalPos.Y);
}

bool ATypeceptorHUD::HandleViewportTouch(const FVector2D& ViewportPos)
{
	return HandleMouseClick(ViewportToCanvasPos(ViewportPos));
}

void ATypeceptorHUD::ToggleVirtualKeyboard()
{
	bVirtualKeyboardEnabled = !bVirtualKeyboardEnabled;
}

void ATypeceptorHUD::SetVirtualKeyboardEnabled(bool bEnable)
{
	bVirtualKeyboardEnabled = bEnable;
}

float ATypeceptorHUD::GetVirtualKeyboardHeight(float W, float H, bool bPortrait) const
{
	return bPortrait
		? FMath::Clamp(H * 0.255f, 220.0f * UiScale, 320.0f * UiScale)
		: FMath::Clamp(H * 0.27f, 210.0f * UiScale, 285.0f * UiScale);
}

void ATypeceptorHUD::RegisterButton(const FBox2D& Bounds, TFunction<void()> Callback)
{
	FrameButtons.Add({ Bounds, MoveTemp(Callback) });
}

FSlateFontInfo ATypeceptorHUD::MakeFont(int32 PointSize, bool bBoldAscii) const
{
	const int32 ScaledPt = FMath::Clamp(FMath::RoundToInt(PointSize * UiScale), 11, 72);
	if (VectorFontObject)
	{
		return bBoldAscii
			? FSlateFontInfo(VectorFontObject, ScaledPt, FName(TEXT("Bold")))
			: FSlateFontInfo(VectorFontObject, ScaledPt);
	}
	return FSlateFontInfo();
}

FVector2D ATypeceptorHUD::MeasureVectorText(const FString& Text, int32 PointSize, float LetterSpacing, bool bBoldAscii) const
{
	if (Text.IsEmpty()) return FVector2D::ZeroVector;
	const FSlateFontInfo FontInfo = MakeFont(PointSize, bBoldAscii);
	if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
	{
		const TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		FVector2D Measured = FontMeasure->Measure(Text, FontInfo);
		Measured.X += FMath::Max(0, Text.Len() - 1) * LetterSpacing * UiScale;
		return Measured;
	}
	return FVector2D(Text.Len() * PointSize * 0.8f, PointSize * 1.35f);
}

void ATypeceptorHUD::DrawVectorText(const FString& Text, float X, float Y, int32 PointSize, const FLinearColor& Col, bool bOutline, float LetterSpacing, bool bBoldAscii)
{
	if (!Canvas || Text.IsEmpty()) return;
	const FSlateFontInfo FontInfo = MakeFont(PointSize, bBoldAscii);
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), FontInfo, Col);
	Item.HorizSpacingAdjust = LetterSpacing * UiScale;
	Item.bOutlined = bOutline && PointSize >= 22;
	Item.OutlineColor = FLinearColor(0.0f, 0.0f, 0.0f, Col.A * 0.55f);
	Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, Col.A * 0.68f), FVector2D(0.0f, 1.4f));
	Canvas->DrawItem(Item);
}

void ATypeceptorHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GetWorld()) return;

	FrameButtons.Reset();

	ATypeceptorGameMode* GM = GetWorld()->GetAuthGameMode<ATypeceptorGameMode>();
	if (!GM) return;

	const double NowSec = FPlatformTime::Seconds();
	const float HudDt = FMath::Clamp(static_cast<float>(NowSec - GLastHudTime), 0.002f, 0.05f);
	GLastHudTime = NowSec;

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	LastCanvasSize = FVector2D(W, H);
	if (Canvas->Canvas)
	{
		// UGameViewportClient::Draw calls CanvasObject->ApplySafeZoneTransform() before DrawHUD(),
		// pushing a translation (e.g. Dynamic Island top inset) onto FCanvas while shrinking ClipX/ClipY.
		// Inverting FCanvas::GetTransform() maps physical viewport touch/mouse pixels to exact DrawHUD coordinates!
		ViewportToCanvasMatrix = Canvas->Canvas->GetTransform().InverseFast();
	}
	else
	{
		ViewportToCanvasMatrix = FMatrix::Identity;
	}

	bIsPortraitLayout = (H > W);
	UiScale = bIsPortraitLayout
		? FMath::Clamp(W / 920.0f, 0.72f, 1.35f)
		: FMath::Clamp(W / 1440.0f, 0.88f, 1.45f);

	const bool bShowVirtualKeyboard = bVirtualKeyboardEnabled
		&& (GM->GetGamePhase() == ETypeceptorGamePhase::Combat || GM->GetGamePhase() == ETypeceptorGamePhase::GameOver);

	const bool bEngineAppliedSafeZone = (Canvas->UnsafeSizeY > Canvas->SizeY) || (Canvas->UnsafeSizeX > Canvas->SizeX);
#if PLATFORM_IOS
	SafeTopInset = bEngineAppliedSafeZone ? (10.0f * UiScale) : (bIsPortraitLayout ? FMath::Max(54.0f * UiScale, H * 0.064f) : (20.0f * UiScale));
	SafeBottomInset = bEngineAppliedSafeZone ? (8.0f * UiScale) : (bIsPortraitLayout ? FMath::Max(28.0f * UiScale, H * 0.034f) : (18.0f * UiScale));
#else
	SafeTopInset = bIsPortraitLayout ? (18.0f * UiScale) : 16.0f;
	SafeBottomInset = bIsPortraitLayout ? (14.0f * UiScale) : (14.0f * UiScale);
#endif

	const float BottomSafePad = SafeBottomInset;
	const float KeyboardH = bShowVirtualKeyboard ? GetVirtualKeyboardHeight(W, H, bIsPortraitLayout) : 0.0f;
	const float DeckH = bIsPortraitLayout ? 82.0f * UiScale : 96.0f * UiScale;
	const float PortraitUtilityRowH = bIsPortraitLayout ? 46.0f * UiScale : 0.0f;

	const float InstrumentY = bIsPortraitLayout ? SafeTopInset + 155.f * UiScale : H * 0.475f;
	const bool bFlightInstruments = bIsPortraitLayout && GM->GetGamePhase() == ETypeceptorGamePhase::Combat;
	TopReservedHeight = bIsPortraitLayout ? (SafeTopInset + (bFlightInstruments ? 188.f : 144.f) * UiScale) : 104.0f * UiScale;
	BottomReservedHeight = BottomSafePad + DeckH + PortraitUtilityRowH + (bShowVirtualKeyboard ? (KeyboardH + 12.0f * UiScale) : 16.0f * UiScale);

	FVector2D MousePos(-9999.f, -9999.f);
	bool bHasMouse = false;
	if (APlayerController* PC = GetOwningPlayerController())
	{
		float MX = 0.f, MY = 0.f;
		if (PC->GetMousePosition(MX, MY))
		{
			MousePos = ViewportToCanvasPos(FVector2D(MX, MY));
			bHasMouse = true;
		}
	}

	// Immersive Fighter Cockpit HUD Overlay (Dynamic Banking Horizon Ladder + Peripheral Supersonic Speed Streaks!)
	if (GM->GetGamePhase() == ETypeceptorGamePhase::Combat)
	{
		ATypeceptorJetPawn* Jet = GM->GetPlayerJet();
		const bool bFirstPerson = !Jet || Jet->IsFirstPersonView();
		const float RollDeg = Jet ? Jet->GetCurrentVisualRollDeg() : 0.0f;
		const float BankRad = FMath::DegreesToRadians(-RollDeg * 0.45f);
		const float CosR = FMath::Cos(BankRad);
		const float SinR = FMath::Sin(BankRad);
		const FVector2D ScreenMid(W * 0.5f, bIsPortraitLayout ? (TopReservedHeight + (H - TopReservedHeight - BottomReservedHeight) * 0.52f) : (H * 0.49f));

		// Subtle translucent cyan fighter pitch/roll horizon bars on left & right wings of HUD
		const FColor HorizonCol = FLinearColor(0.18f, 0.90f, 1.0f, bFirstPerson ? 0.36f : 0.28f).ToFColor(true);
		const float HorizonInner = bIsPortraitLayout ? 190.f * UiScale : 310.f * UiScale;
		const float HorizonOuter = bIsPortraitLayout ? 255.f * UiScale : 395.f * UiScale;
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const FVector2D P0(Side * HorizonInner, 0.f);
			const FVector2D P1(Side * HorizonOuter, 0.f);
			const FVector2D P2(Side * HorizonInner, 16.f * UiScale);
			auto RotPt = [&](const FVector2D& P)
			{
				return FVector2D(ScreenMid.X + P.X * CosR - P.Y * SinR, ScreenMid.Y + P.X * SinR + P.Y * CosR);
			};
			const FVector2D A = RotPt(P0), B = RotPt(P1), C = RotPt(P2);
			Draw2DLine(A.X, A.Y, B.X, B.Y, HorizonCol);
			Draw2DLine(A.X, A.Y, C.X, C.Y, HorizonCol);

			if (bFirstPerson)
			{
				// Upper & lower holographic pitch ladder rungs (+/- 10 deg) exclusive to 1st-person cockpit HUD!
				for (int32 PitchStep = -1; PitchStep <= 1; PitchStep += 2)
				{
					const float RungY = PitchStep * (bIsPortraitLayout ? 92.f : 110.f) * UiScale;
					const FVector2D R0Pt = RotPt(FVector2D(Side * (HorizonInner * 0.82f), RungY));
					const FVector2D R1Pt = RotPt(FVector2D(Side * (HorizonInner * 0.82f + 46.f * UiScale), RungY));
					const FVector2D R2Pt = RotPt(FVector2D(Side * (HorizonInner * 0.82f), RungY - PitchStep * 10.f * UiScale));
					Draw2DLine(R0Pt.X, R0Pt.Y, R1Pt.X, R1Pt.Y, HorizonCol);
					Draw2DLine(R0Pt.X, R0Pt.Y, R2Pt.X, R2Pt.Y, HorizonCol);
				}
			}
		}

		if (bFirstPerson)
		{
			// Center holographic boresight / flight-path marker (subtle so it never obscures enemy words!)
			const FColor BoreCol = FLinearColor(0.22f, 1.0f, 0.78f, 0.34f).ToFColor(true);
			const float BoreR = 9.0f * UiScale;
			const float BoreWing = 22.0f * UiScale;
			Draw2DLine(ScreenMid.X - BoreR - BoreWing, ScreenMid.Y, ScreenMid.X - BoreR, ScreenMid.Y, BoreCol);
			Draw2DLine(ScreenMid.X + BoreR, ScreenMid.Y, ScreenMid.X + BoreR + BoreWing, ScreenMid.Y, BoreCol);
			Draw2DLine(ScreenMid.X, ScreenMid.Y - BoreR - 10.f * UiScale, ScreenMid.X, ScreenMid.Y - BoreR, BoreCol);
			Draw2DLine(ScreenMid.X - BoreR, ScreenMid.Y - BoreR, ScreenMid.X + BoreR, ScreenMid.Y - BoreR, BoreCol);
			Draw2DLine(ScreenMid.X - BoreR, ScreenMid.Y + BoreR, ScreenMid.X + BoreR, ScreenMid.Y + BoreR, BoreCol);
			Draw2DLine(ScreenMid.X - BoreR, ScreenMid.Y - BoreR, ScreenMid.X - BoreR, ScreenMid.Y + BoreR, BoreCol);
			Draw2DLine(ScreenMid.X + BoreR, ScreenMid.Y - BoreR, ScreenMid.X + BoreR, ScreenMid.Y + BoreR, BoreCol);

			// Holographic magnetic heading tape at top of cockpit glass
			const int32 HeadingDeg = (90 + FMath::RoundToInt(RollDeg * 0.35f) + 360) % 360;
			const FString HdgStr = FString::Printf(TEXT("航向 %03d°  |  高度 1850m"), HeadingDeg);
			const FVector2D HdgSz = MeasureVectorText(HdgStr, 11, 0.4f, false);
			const float HdgY = bIsPortraitLayout ? InstrumentY : TopReservedHeight + 4.0f * UiScale;
			DrawVectorText(HdgStr, W * 0.5f - HdgSz.X * 0.5f, HdgY, 11, FLinearColor(0.32f, 0.96f, 0.84f, 0.78f), true, 0.4f, false);
			Draw2DLine(W * 0.5f - 85.f * UiScale, HdgY + HdgSz.Y + 3.f * UiScale, W * 0.5f + 85.f * UiScale, HdgY + HdgSz.Y + 3.f * UiScale, BoreCol);
		}

		// Peripheral radial Mach speed ticks along outer screen edges during high-G / high-combo / focus overdrive!
		const float SpeedIntensity = FMath::Clamp(GM->GetComboCount() / 10.0f + (GM->GetFocusRemaining() > 0.f ? 0.6f : 0.22f) + FMath::Abs(RollDeg) / 70.0f, 0.18f, 1.0f);
		const float TimeSec = GetWorld()->GetTimeSeconds();
		for (int32 i = 0; i < 16 && SpeedIntensity > 0.65f; ++i)
		{
			const float Angle = (i / 16.0f) * PI * 2.0f + FMath::Sin(TimeSec * 0.5f + i) * 0.04f;
			const FVector2D Dir(FMath::Cos(Angle), FMath::Sin(Angle) * 0.68f);
			const float Cycle = FMath::Fmod(TimeSec * (2.6f + SpeedIntensity * 2.2f) + i * 0.37f, 1.0f);
			const float R0 = FMath::Lerp(W * 0.34f, W * 0.52f, Cycle);
			const float R1 = R0 + (34.0f + SpeedIntensity * 58.0f) * UiScale;
			const FLinearColor StreakCol(0.30f, 0.94f, 1.0f, (1.0f - Cycle) * 0.24f * SpeedIntensity);
			Draw2DLine(ScreenMid.X + Dir.X * R0, ScreenMid.Y + Dir.Y * R0,
				ScreenMid.X + Dir.X * R1, ScreenMid.Y + Dir.Y * R1, StreakCol.ToFColor(true));
		}

		// Cockpit Mach & G-Load mini telemetry pods on far left/right HUD wing
		const float MachVal = 1.85f + SpeedIntensity * 0.95f;
		const float GLoad = 1.0f + FMath::Abs(RollDeg) * 0.14f;
		const FString MachStr = bIsPortraitLayout ? FString::Printf(TEXT("%.2f M"), MachVal) : FString::Printf(TEXT("马赫 %.2f M"), MachVal);
		const FString GStr = bIsPortraitLayout ? FString::Printf(TEXT("%.1f G"), GLoad) : FString::Printf(TEXT("过载 %.1f G"), GLoad);
		const FVector2D MachSz = MeasureVectorText(MachStr, 12, 0.f, false);
		const FVector2D GSz = MeasureVectorText(GStr, 12, 0.f, false);

		DrawBoxWithBorder(18.f * UiScale, InstrumentY - 6.f * UiScale, MachSz.X + 22.f * UiScale, MachSz.Y + 12.f * UiScale,
			FLinearColor(0.01f, 0.04f, 0.09f, 0.80f), FLinearColor(0.18f, 0.88f, 1.0f, 0.72f), 1.5f);
		DrawVectorText(MachStr, 29.f * UiScale, InstrumentY, 12, FLinearColor(0.45f, 0.96f, 1.0f, 0.96f), true, 0.f, false);

		const float GBoxW = GSz.X + 22.f * UiScale;
		DrawBoxWithBorder(W - GBoxW - 18.f * UiScale, InstrumentY - 6.f * UiScale, GBoxW, GSz.Y + 12.f * UiScale,
			FLinearColor(0.01f, 0.04f, 0.09f, 0.80f), FLinearColor(0.18f, 0.88f, 1.0f, 0.72f), 1.5f);
		DrawVectorText(GStr, W - GBoxW - 7.f * UiScale, InstrumentY, 12, FLinearColor(0.45f, 0.96f, 1.0f, 0.96f), true, 0.f, false);
	}

	DrawTopTelemetryBar(GM, W, H);

	if (GM->GetGamePhase() == ETypeceptorGamePhase::Combat)
	{
		DrawEnemyTargetsAndWarnings(GM, W, H, MousePos, bHasMouse);
	}
	else if (GM->GetGamePhase() == ETypeceptorGamePhase::Upgrading)
	{
		DrawUpgradeSelectionOverlay(GM, W, H, MousePos, bHasMouse);
	}
	else if (GM->GetGamePhase() == ETypeceptorGamePhase::GameOver)
	{
		DrawDebriefingOverlay(GM, W, H, MousePos, bHasMouse);
	}

	// Render expanding hit-confirm kill markers when enemies explode!
	for (int32 i = GKillBursts.Num() - 1; i >= 0; --i)
	{
		GKillBursts[i].Age += HudDt;
		if (GKillBursts[i].Age >= 0.65f)
		{
			GKillBursts.RemoveAt(i);
			continue;
		}
		const float T = GKillBursts[i].Age / 0.65f;
		const float Alpha = 1.0f - T;
		const float Rad = FMath::Lerp(16.0f, 64.0f, FMath::Sqrt(T)) * UiScale;
		const FVector2D C = GKillBursts[i].ScreenPos;
		const FColor HitCol = FLinearColor(1.0f, 0.78f, 0.22f, Alpha).ToFColor(true);
		Draw2DLine(C.X - Rad, C.Y - Rad, C.X - Rad * 0.35f, C.Y - Rad * 0.35f, HitCol);
		Draw2DLine(C.X + Rad, C.Y - Rad, C.X + Rad * 0.35f, C.Y - Rad * 0.35f, HitCol);
		Draw2DLine(C.X - Rad, C.Y + Rad, C.X - Rad * 0.35f, C.Y + Rad * 0.35f, HitCol);
		Draw2DLine(C.X + Rad, C.Y + Rad, C.X + Rad * 0.35f, C.Y + Rad * 0.35f, HitCol);
		DrawVectorText(TEXT("击落！"), C.X - 22.f * UiScale, C.Y - Rad - 20.f * UiScale, 14, FLinearColor(1.0f, 0.88f, 0.30f, Alpha), true, 0.f, false);
	}

	DrawBottomFireControlDeck(GM, W, H, MousePos, bHasMouse);
	if (bShowVirtualKeyboard)
	{
		const float KeyboardY = H - BottomSafePad - KeyboardH;
		DrawVirtualKeyboard(GM, W, H, KeyboardY, KeyboardH, MousePos, bHasMouse);
	}

	if (GM->GetStatusBannerAlpha() > 0.01f && !GM->GetStatusBannerText().IsEmpty())
	{
		const float Alpha = GM->GetStatusBannerAlpha();
		FLinearColor Col = GM->GetStatusBannerColor();
		Col.A = Alpha;
		const FVector2D TxtSz = MeasureVectorText(GM->GetStatusBannerText(), bIsPortraitLayout ? 15 : 17, 0.5f, false);
		const float BX = W * 0.5f - TxtSz.X * 0.5f - 24.f;
		const float BY = bIsPortraitLayout ? (TopReservedHeight + 6.0f * UiScale) : (78.0f * UiScale);
		DrawBoxWithBorder(BX, BY, TxtSz.X + 48.f, TxtSz.Y + 18.f, FLinearColor(0.01f, 0.03f, 0.07f, 0.90f * Alpha), Col, 2.0f);
		DrawVectorText(GM->GetStatusBannerText(), W * 0.5f - TxtSz.X * 0.5f, BY + 9.f, bIsPortraitLayout ? 15 : 17, Col, true, 0.5f, false);
	}
}

void ATypeceptorHUD::DrawTopTelemetryBar(ATypeceptorGameMode* GM, float W, float H)
{
	const float HullPct = FMath::Clamp(GM->GetPlayerHull() / FMath::Max(1.0f, GM->GetMaxPlayerHull()), 0.0f, 1.0f);
	const FLinearColor HullCol = (HullPct > 0.40f) ? FLinearColor(0.24f, 0.96f, 0.62f) : FLinearColor(1.0f, 0.25f, 0.20f);
	const float EnPct = FMath::Clamp(GM->GetTacticalEnergy() / 80.0f, 0.0f, 1.0f);
	const int32 Cleared = GM->GetWaveClearedCount();
	const int32 Quota = FMath::Max(1, GM->GetWaveTotalQuota());
	const FString BiomeStr = GM->GetCurrentBiomeName();
	const float WavePct = FMath::Clamp(static_cast<float>(Cleared) / static_cast<float>(Quota), 0.0f, 1.0f);
	const FLinearColor ComboCol = (GM->GetComboCount() >= 5) ? FLinearColor(1.0f, 0.78f, 0.15f) : FLinearColor(0.84f, 0.93f, 1.0f);

	if (bIsPortraitLayout)
	{
		const float Pad = 16.0f * UiScale;
		const float TopY = SafeTopInset;
		const float FullW = W - Pad * 2.0f;
		const float WaveBoxH = 54.0f * UiScale;

		const FString WaveStr = (GM->GetCurrentWave() % 5 == 0 && GM->GetCurrentWave() > 0)
			? FString::Printf(TEXT("第 %d 关【%s · B-2】  进度 %d/%d  得分 %d"), GM->GetCurrentWave(), *BiomeStr, Cleared, Quota, GM->GetScore())
			: FString::Printf(TEXT("第 %d 关【%s】  敌机 %d/%d  得分 %d"), GM->GetCurrentWave(), *BiomeStr, Cleared, Quota, GM->GetScore());
		const FVector2D WaveSz = MeasureVectorText(WaveStr, 14, 0.3f, false);
		DrawBoxWithBorder(Pad, TopY, FullW, WaveBoxH,
			FLinearColor(0.01f, 0.04f, 0.08f, 0.90f), FLinearColor(0.56f, 0.78f, 0.84f, 0.82f), 2.0f);
		DrawVectorText(WaveStr, W * 0.5f - WaveSz.X * 0.5f, TopY + 8.0f * UiScale, 14, FLinearColor(0.94f, 0.98f, 1.0f), true, 0.3f, false);
		DrawRect(FLinearColor(0.08f, 0.14f, 0.22f, 0.9f), Pad + 14.f * UiScale, TopY + WaveBoxH - 13.f * UiScale, FullW - 28.f * UiScale, 6.f * UiScale);
		DrawRect(FLinearColor(0.22f, 0.96f, 0.72f, 1.0f), Pad + 14.f * UiScale, TopY + WaveBoxH - 13.f * UiScale, (FullW - 28.f * UiScale) * WavePct, 6.f * UiScale);

		const float Row2Y = TopY + WaveBoxH + 8.0f * UiScale;
		const float Gap = 10.0f * UiScale;
		const float HalfW = (FullW - Gap) * 0.5f;
		const float SubH = 74.0f * UiScale;

		DrawBoxWithBorder(Pad, Row2Y, HalfW, SubH, FLinearColor(0.009f, 0.027f, 0.052f, 0.81f), FLinearColor(0.56f, 0.78f, 0.84f, 0.82f), 1.8f);
		DrawVectorText(FString::Printf(TEXT("装甲 %.0f/%.0f"), GM->GetPlayerHull(), GM->GetMaxPlayerHull()), Pad + 10.f * UiScale, Row2Y + 6.f * UiScale, 12, HullCol, true, 0.f, false);
		DrawRect(FLinearColor(0.08f, 0.12f, 0.18f, 0.9f), Pad + 10.f * UiScale, Row2Y + 25.f * UiScale, HalfW - 20.f * UiScale, 9.f * UiScale);
		DrawRect(HullCol, Pad + 10.f * UiScale, Row2Y + 25.f * UiScale, (HalfW - 20.f * UiScale) * HullPct, 9.f * UiScale);
		DrawVectorText(FString::Printf(TEXT("热诱弹 %.0f%%"), FMath::Min(100.f, EnPct * 100.f)), Pad + 10.f * UiScale, Row2Y + 38.f * UiScale, 11, FLinearColor(0.95f, 0.80f, 0.30f), true, 0.f, false);
		DrawRect(FLinearColor(0.08f, 0.12f, 0.18f, 0.9f), Pad + 10.f * UiScale, Row2Y + 56.f * UiScale, HalfW - 20.f * UiScale, 8.f * UiScale);
		DrawRect(FLinearColor(0.96f, 0.74f, 0.18f), Pad + 10.f * UiScale, Row2Y + 56.f * UiScale, (HalfW - 20.f * UiScale) * EnPct, 8.f * UiScale);

		const float RX = Pad + HalfW + Gap;
		DrawBoxWithBorder(RX, Row2Y, HalfW, SubH, FLinearColor(0.009f, 0.027f, 0.052f, 0.81f), FLinearColor(0.56f, 0.78f, 0.84f, 0.82f), 1.8f);
		DrawVectorText(FString::Printf(TEXT("速度 %.0f  准确 %.0f%%"), GM->GetLiveWPM(), GM->GetAccuracyPercent()), RX + 10.f * UiScale, Row2Y + 12.f * UiScale, 12, FLinearColor(0.25f, 1.0f, 0.72f), true, 0.f, false);
		DrawVectorText(FString::Printf(TEXT("连击 x%d  |  击落 %d"), GM->GetComboCount(), GM->GetTotalKills()), RX + 10.f * UiScale, Row2Y + 42.f * UiScale, 13, ComboCol, true, 0.f, false);
		return;
	}

	const float Pad = 20.0f * UiScale;
	const float PanelW = 325.0f * UiScale;
	const float PanelH = 78.0f * UiScale;

	DrawBoxWithBorder(Pad, 16.f, PanelW, PanelH, FLinearColor(0.009f, 0.027f, 0.052f, 0.81f), FLinearColor(0.56f, 0.78f, 0.84f, 0.82f), 2.0f);

	DrawVectorText(FString::Printf(TEXT("歼-20    /    装甲   %.0f / %.0f"), GM->GetPlayerHull(), GM->GetMaxPlayerHull()), Pad + 14.f, 20.f, 13, HullCol, true, 0.f, false);
	DrawRect(FLinearColor(0.08f, 0.12f, 0.18f, 0.9f), Pad + 14.f, 43.f * UiScale, PanelW - 28.f, 6.f * UiScale);
	DrawRect(HullCol, Pad + 14.f, 43.f * UiScale, (PanelW - 28.f) * HullPct, 6.f * UiScale);

	DrawVectorText(FString::Printf(TEXT("应急热诱弹充能  %.0f%%"), FMath::Min(100.f, EnPct * 100.f)), Pad + 14.f, 55.f * UiScale, 12, FLinearColor(0.95f, 0.80f, 0.30f), true, 0.f, false);
	DrawRect(FLinearColor(0.08f, 0.12f, 0.18f, 0.9f), Pad + 14.f, 76.f * UiScale, PanelW - 28.f, 5.f * UiScale);
	DrawRect(FLinearColor(0.96f, 0.74f, 0.18f), Pad + 14.f, 76.f * UiScale, (PanelW - 28.f) * EnPct, 5.f * UiScale);

	const FString WaveStr = (GM->GetCurrentWave() % 5 == 0 && GM->GetCurrentWave() > 0)
		? FString::Printf(TEXT("%02d   /   %s · B-2    ·    进度 %d / %d    ·    得分 %06d"), GM->GetCurrentWave(), *BiomeStr, Cleared, Quota, GM->GetScore())
		: FString::Printf(TEXT("%02d   /   %s    ·    拦截 %d / %d    ·    得分 %06d"), GM->GetCurrentWave(), *BiomeStr, Cleared, Quota, GM->GetScore());
	const FVector2D WaveSz = MeasureVectorText(WaveStr, 15, 0.4f, false);
	const float MidBoxW = WaveSz.X + 48.f;
	const float MidBoxX = W * 0.5f - MidBoxW * 0.5f;
	DrawBoxWithBorder(MidBoxX, 16.f, MidBoxW, WaveSz.Y + 28.f,
		FLinearColor(0.01f, 0.04f, 0.08f, 0.90f), FLinearColor(0.56f, 0.78f, 0.84f, 0.82f), 2.0f);
	DrawVectorText(WaveStr, W * 0.5f - WaveSz.X * 0.5f, 22.f, 15, FLinearColor(0.94f, 0.98f, 1.0f), true, 0.4f, false);

	DrawRect(FLinearColor(0.08f, 0.14f, 0.22f, 0.9f), MidBoxX + 16.f, 22.f + WaveSz.Y + 7.f, MidBoxW - 32.f, 6.f * UiScale);
	DrawRect(FLinearColor(0.22f, 0.96f, 0.72f, 1.0f), MidBoxX + 16.f, 22.f + WaveSz.Y + 7.f, (MidBoxW - 32.f) * WavePct, 6.f * UiScale);

	const float RX = W - PanelW - Pad;
	DrawBoxWithBorder(RX, 16.f, PanelW, PanelH, FLinearColor(0.009f, 0.027f, 0.052f, 0.81f), FLinearColor(0.56f, 0.78f, 0.84f, 0.82f), 2.0f);
	DrawVectorText(FString::Printf(TEXT("速度   %.0f 词/分     准确率   %.0f%%"), GM->GetLiveWPM(), GM->GetAccuracyPercent()), RX + 14.f, 23.f, 13, FLinearColor(0.25f, 1.0f, 0.72f), true, 0.f, false);
	DrawVectorText(FString::Printf(TEXT("连击   ×%d       击落   %d 架"), GM->GetComboCount(), GM->GetTotalKills()), RX + 14.f, 52.f * UiScale, 14, ComboCol, true, 0.f, false);
}

void ATypeceptorHUD::DrawEnemyTargetsAndWarnings(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC) return;

	// Spawn a kill-confirm HUD burst whenever an enemy was just destroyed!
	for (auto It = GLastKnownScreenPos.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			if (GM->GetTotalKills() > GLastSeenKills)
			{
				GKillBursts.Add({ It.Value(), 0.0f });
			}
			It.RemoveCurrent();
		}
	}
	GLastSeenKills = GM->GetTotalKills();
	for (auto It = GSmoothedPlateCenters.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid()) It.RemoveCurrent();
	}

	const bool bJammed = GM->IsEWJammerActive();
	const FString& Buffer = GM->GetInputBuffer();
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 12.0f);
	const float SmoothDt = FMath::Clamp(GetWorld()->GetDeltaSeconds(), 0.002f, 0.05f);

	struct FProjectedEnemyHud
	{
		ATypeceptorEnemy* Enemy = nullptr;
		FVector2D BodyScreen = FVector2D::ZeroVector;
		FVector2D LabelCenter = FVector2D::ZeroVector;
		FVector2D EstPlateSize = FVector2D::ZeroVector;
		ETypeceptorLockState LockState = ETypeceptorLockState::Scanning;
		FLinearColor Col = FLinearColor::Green;
		UTexture2D* ReticleTex = nullptr;
		float ReticleSize = 100.0f;
		int32 MatchedChars = 0;
		int32 FontPt = 30;
	};
	TArray<FProjectedEnemyHud> OnScreenTargets;

	for (ATypeceptorEnemy* Enemy : GM->GetActiveEnemies())
	{
		if (!IsValid(Enemy)) continue;

		FVector2D BodyScreen, AnchorScreen;
		const bool bProjBody = PC->ProjectWorldLocationToScreen(Enemy->GetActorLocation(), BodyScreen, true);
		PC->ProjectWorldLocationToScreen(Enemy->GetHudWorldAnchor(), AnchorScreen, true);

		if (bProjBody)
		{
			GLastKnownScreenPos.Add(Enemy, BodyScreen);
		}

		const float MinPlayY = TopReservedHeight + 12.0f * UiScale;
		const float MaxPlayY = FMath::Max(MinPlayY + 120.0f * UiScale, H - BottomReservedHeight - 28.0f * UiScale);
		const bool bOnScreen = bProjBody
			&& BodyScreen.X >= 36.f && BodyScreen.X <= W - 36.f
			&& BodyScreen.Y >= 56.f && BodyScreen.Y <= MaxPlayY + 40.f;

		if (!bOnScreen)
		{
			if (!Enemy->bMissileInbound && !Enemy->bCoreProtectedByParts)
			{
				const FVector2D Clamped(
					FMath::Clamp(BodyScreen.X, 95.0f, W - 95.0f),
					FMath::Clamp(BodyScreen.Y, MinPlayY + 20.0f, MaxPlayY - 30.0f));
				const FLinearColor WarnCol = (Enemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
					? FLinearColor(1.0f, 0.22f, 0.16f, 0.85f + 0.15f * Pulse)
					: FLinearColor(0.25f, 1.0f, 0.70f, 0.85f);

				if (TexMissileWarn)
				{
					Canvas->K2_DrawTexture(TexMissileWarn, Clamped - FVector2D(26.f, 26.f), FVector2D(52.f, 52.f),
						FVector2D::ZeroVector, FVector2D::UnitVector, WarnCol, BLEND_Translucent);
				}
				const int32 MatchC = (!Buffer.IsEmpty() && Enemy->AssignedWord.StartsWith(Buffer, ESearchCase::IgnoreCase)) ? Buffer.Len() : 0;
				DrawWordAndMeaningBadge(Enemy->AssignedWord, Enemy->ChineseMeaning, MatchC, Clamped.X, Clamped.Y + 48.f, 22, WarnCol, false, true);
			}
			continue;
		}

		FProjectedEnemyHud Entry;
		Entry.Enemy = Enemy;
		Entry.BodyScreen = BodyScreen;
		Entry.LockState = GM->EvaluateEnemyLockState(Enemy);
		Entry.Col = FLinearColor(0.26f, 1.0f, 0.65f, 0.98f);
		Entry.ReticleTex = TexReticleScan;
		Entry.ReticleSize = 104.0f * UiScale;
		Entry.FontPt = 30;

		if (Enemy->EnemyKind == ETypeceptorEnemyKind::HeavyGunship || Enemy->EnemyKind == ETypeceptorEnemyKind::EWJammer
			|| Enemy->EnemyKind == ETypeceptorEnemyKind::ArsenalBoss || Enemy->EnemyKind == ETypeceptorEnemyKind::BossSubPart)
		{
			Entry.ReticleTex = TexReticleHex ? TexReticleHex : TexReticleScan;
			Entry.ReticleSize = 122.0f * UiScale;
			Entry.FontPt = 31;
			if (Enemy->EnemyKind == ETypeceptorEnemyKind::EWJammer)
			{
				Entry.Col = FLinearColor(0.88f, 0.40f, 1.0f, 1.0f);
			}
		}

		if (Enemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile && Entry.LockState == ETypeceptorLockState::Scanning)
		{
			Entry.Col = FLinearColor(1.0f, 0.36f, 0.16f, 1.0f);
			Entry.ReticleSize = (94.0f + 10.0f * Pulse) * UiScale;
			Entry.FontPt = 29;
		}

		switch (Entry.LockState)
		{
		case ETypeceptorLockState::Matching:
			Entry.Col = FLinearColor(1.0f, 0.80f, 0.16f, 1.0f);
			if (TexReticleMatch) Entry.ReticleTex = TexReticleMatch;
			Entry.ReticleSize = 118.0f * UiScale;
			Entry.MatchedChars = Buffer.Len();
			Entry.FontPt = 33;
			break;

		case ETypeceptorLockState::Locked:
			Entry.Col = FLinearColor(1.0f, 0.24f, 0.24f, 1.0f);
			if (TexReticleLock) Entry.ReticleTex = TexReticleLock;
			Entry.ReticleSize = (128.0f - 10.0f * Pulse) * UiScale;
			Entry.MatchedChars = Enemy->AssignedWord.Len();
			Entry.FontPt = 36;
			break;

		case ETypeceptorLockState::Inbound:
			Entry.Col = FLinearColor(0.55f, 0.68f, 0.78f, 0.65f);
			Entry.ReticleSize = 72.0f * UiScale;
			Entry.FontPt = 18;
			break;

		default:
			break;
		}

		const FVector2D WordSz = MeasureVectorText(Enemy->AssignedWord, Entry.FontPt, 2.0f, true);
		const FVector2D CnSz = Enemy->ChineseMeaning.IsEmpty() ? FVector2D::ZeroVector : MeasureVectorText(Enemy->ChineseMeaning, 15, 0.5f, false);
		Entry.EstPlateSize = FVector2D(
			FMath::Max(WordSz.X, CnSz.X) + 38.f * UiScale,
			WordSz.Y + (CnSz.Y > 0.f ? CnSz.Y + 6.f * UiScale : 0.f) + 20.f * UiScale);

		const float RawY = FMath::Min(AnchorScreen.Y, BodyScreen.Y - Entry.ReticleSize * 0.48f) - Entry.EstPlateSize.Y * 0.45f - 8.0f * UiScale;
		const FVector2D DesiredCenter(
			FMath::Clamp(BodyScreen.X, Entry.EstPlateSize.X * 0.55f + 16.f, W - Entry.EstPlateSize.X * 0.55f - 16.f),
			FMath::Clamp(RawY, MinPlayY, MaxPlayY));

		// Smoothly damp 2D word plate coordinates so words stay steady & easy to read even while 3D jets pull 50-deg dogfight rolls!
		if (FVector2D* PrevSmooth = GSmoothedPlateCenters.Find(Enemy))
		{
			*PrevSmooth = FMath::Vector2DInterpTo(*PrevSmooth, DesiredCenter, SmoothDt, 7.5f);
			Entry.LabelCenter = *PrevSmooth;
		}
		else
		{
			GSmoothedPlateCenters.Add(Enemy, DesiredCenter);
			Entry.LabelCenter = DesiredCenter;
		}

		OnScreenTargets.Add(Entry);
	}

	// 2D Anti-Overlap Pass so dual-line word+meaning plates NEVER overlap each other!
	OnScreenTargets.Sort([](const FProjectedEnemyHud& A, const FProjectedEnemyHud& B)
	{
		return A.LabelCenter.Y < B.LabelCenter.Y;
	});
	for (int32 Pass = 0; Pass < 4; ++Pass)
	{
		for (int32 i = 0; i < OnScreenTargets.Num(); ++i)
		{
			for (int32 j = i + 1; j < OnScreenTargets.Num(); ++j)
			{
				const float MinDX = (OnScreenTargets[i].EstPlateSize.X + OnScreenTargets[j].EstPlateSize.X) * 0.5f + 14.0f;
				const float MinDY = (OnScreenTargets[i].EstPlateSize.Y + OnScreenTargets[j].EstPlateSize.Y) * 0.5f + 10.0f;
				const float DX = FMath::Abs(OnScreenTargets[i].LabelCenter.X - OnScreenTargets[j].LabelCenter.X);
				const float DY = OnScreenTargets[j].LabelCenter.Y - OnScreenTargets[i].LabelCenter.Y;
				if (DX < MinDX && DY < MinDY)
				{
					const float Push = (MinDY - DY) * 0.5f + 1.0f;
					OnScreenTargets[i].LabelCenter.Y = FMath::Max(TopReservedHeight + 8.0f * UiScale, OnScreenTargets[i].LabelCenter.Y - Push);
					OnScreenTargets[j].LabelCenter.Y = FMath::Min(FMath::Max(TopReservedHeight + 120.0f * UiScale, H - BottomReservedHeight - 24.0f * UiScale), OnScreenTargets[j].LabelCenter.Y + Push);
				}
			}
		}
	}

	for (const FProjectedEnemyHud& T : OnScreenTargets)
	{
		ATypeceptorEnemy* Enemy = T.Enemy;
		if (T.ReticleTex)
		{
			Canvas->K2_DrawTexture(
				T.ReticleTex,
				T.BodyScreen - FVector2D(T.ReticleSize * 0.5f, T.ReticleSize * 0.5f),
				FVector2D(T.ReticleSize, T.ReticleSize),
				FVector2D::ZeroVector,
				FVector2D::UnitVector,
				T.Col,
				BLEND_Translucent);
		}

		const FVector2D LineStart(T.LabelCenter.X, T.LabelCenter.Y + T.EstPlateSize.Y * 0.5f);
		const FVector2D LineEnd(T.BodyScreen.X, T.BodyScreen.Y - T.ReticleSize * 0.35f);
		if (FVector2D::DistSquared(LineStart, LineEnd) > 64.0f)
		{
			FLinearColor LineCol = T.Col;
			LineCol.A *= 0.72f;
			Draw2DLine(LineStart.X, LineStart.Y, LineEnd.X, LineEnd.Y, LineCol.ToFColor(true));
		}

		if (Enemy->bCoreProtectedByParts)
		{
			DrawWordAndMeaningBadge(TEXT("护盾保护中"), FString::Printf(TEXT("请先击破 %d 个子部件"), Enemy->AliveSubPartCount),
				0, T.LabelCenter.X, T.LabelCenter.Y, 18, FLinearColor(1.0f, 0.48f, 0.20f, 0.92f), false, true);
		}
		else if (T.LockState == ETypeceptorLockState::Inbound)
		{
			DrawWordAndMeaningBadge(Enemy->AssignedWord, TEXT("导弹追踪命中中..."),
				Enemy->AssignedWord.Len(), T.LabelCenter.X, T.LabelCenter.Y, 20, T.Col, false, true);
		}
		else
		{
			const bool bApplyJam = bJammed && (Enemy->EnemyKind != ETypeceptorEnemyKind::EWJammer)
				&& (Enemy->EnemyKind != ETypeceptorEnemyKind::IncomingMissile)
				&& (T.LockState == ETypeceptorLockState::Scanning);

			const FBox2D EstBox(T.LabelCenter - T.EstPlateSize * 0.5f, T.LabelCenter + T.EstPlateSize * 0.5f);
			const bool bHovered = bHasMouse && EstBox.IsInside(MousePos);

			FBox2D ActualBounds;
			DrawWordAndMeaningBadge(Enemy->AssignedWord, Enemy->ChineseMeaning, T.MatchedChars,
				T.LabelCenter.X, T.LabelCenter.Y, T.FontPt, T.Col, bApplyJam, true, bHovered, &ActualBounds);

			TWeakObjectPtr<ATypeceptorEnemy> WeakEnemy = Enemy;
			RegisterButton(ActualBounds, [GM, WeakEnemy]()
			{
				if (GM && WeakEnemy.IsValid())
				{
					GM->PronounceEnemyWord(WeakEnemy.Get());
				}
			});

			if (Enemy->RemainingStages > 1)
			{
				for (int32 s = 0; s < Enemy->RemainingStages; ++s)
				{
					DrawRect(FLinearColor(1.0f, 0.78f, 0.14f, 1.0f),
						T.LabelCenter.X - (Enemy->RemainingStages * 12.f) + s * 24.f,
						ActualBounds.Min.Y - 9.f, 18.f, 5.f);
				}
			}
		}
	}
}

void ATypeceptorHUD::DrawBottomFireControlDeck(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse)
{
	const FString& Buf = GM->GetInputBuffer();
	const bool bShowKeyboard = bVirtualKeyboardEnabled
		&& (GM->GetGamePhase() == ETypeceptorGamePhase::Combat || GM->GetGamePhase() == ETypeceptorGamePhase::GameOver);
	const float BottomSafePad = SafeBottomInset;
	const float KeyboardH = bShowKeyboard ? GetVirtualKeyboardHeight(W, H, bIsPortraitLayout) : 0.0f;

	const float BarW = bIsPortraitLayout
		? FMath::Min(W - 32.0f * UiScale, 680.0f * UiScale)
		: 580.0f * UiScale;
	const float BarH = bIsPortraitLayout ? 82.0f * UiScale : 96.0f * UiScale;
	const float BarX = W * 0.5f - BarW * 0.5f;
	const float BarY = bShowKeyboard
		? (H - BottomSafePad - KeyboardH - BarH - 10.0f * UiScale)
		: (H - BarH - BottomSafePad);

	ATypeceptorEnemy* LockedEnemy = GM->FindExactLockedEnemy();
	bool bExactLocked = (LockedEnemy != nullptr);

	if (!bExactLocked && !Buf.IsEmpty())
	{
		if ((Buf.Equals(TEXT("flare"), ESearchCase::IgnoreCase) && GM->CanActivateSkill(ETypeceptorSkillId::Flare)) ||
			(GM->GetGamePhase() == ETypeceptorGamePhase::Upgrading && (Buf.Equals(TEXT("a"), ESearchCase::IgnoreCase) || Buf.Equals(TEXT("b"), ESearchCase::IgnoreCase) || Buf.Equals(TEXT("c"), ESearchCase::IgnoreCase))) ||
			(GM->GetGamePhase() == ETypeceptorGamePhase::GameOver && Buf.Equals(TEXT("retry"), ESearchCase::IgnoreCase)))
		{
			bExactLocked = true;
		}
	}

	const FLinearColor FrameTint = bExactLocked
		? FLinearColor(1.0f, 0.25f, 0.25f, 1.0f)
		: (Buf.IsEmpty() ? FLinearColor(0.22f, 0.86f, 0.72f, 0.90f) : FLinearColor(1.0f, 0.78f, 0.16f, 0.98f));

	DrawBoxWithBorder(BarX, BarY, BarW, BarH, FLinearColor(0.01f, 0.03f, 0.06f, 0.92f), FrameTint, 2.5f);
	if (TexCenterFcsBar)
	{
		Canvas->K2_DrawTexture(TexCenterFcsBar, FVector2D(BarX, BarY), FVector2D(BarW, BarH),
			FVector2D::ZeroVector, FVector2D::UnitVector, FrameTint, BLEND_Translucent);
	}

	if (GM->GetGamePhase() == ETypeceptorGamePhase::Upgrading && Buf.IsEmpty())
	{
		const FString Prompt = TEXT("点击上方歼-20改装方案，或按数字键 1 / 2 / 3 装备");
		const FVector2D PSz = MeasureVectorText(Prompt, 16, 0.4f, false);
		DrawVectorText(Prompt, W * 0.5f - PSz.X * 0.5f, BarY + 19.f * UiScale, 16, FLinearColor(0.35f, 0.96f, 0.80f, 0.95f), true, 0.4f, false);
	}
	else if (Buf.IsEmpty())
	{
		const FString Prompt = TEXT("输入敌机完整单词，发射霹雳-15导弹...");
		const FVector2D PSz = MeasureVectorText(Prompt, 19, 0.5f, false);
		DrawVectorText(Prompt, W * 0.5f - PSz.X * 0.5f, BarY + 15.f * UiScale, 19, FLinearColor(0.66f, 0.90f, 0.86f, 0.88f), true, 0.5f, false);
	}
	else if (LockedEnemy && !LockedEnemy->ChineseMeaning.IsEmpty())
	{
		const FString LockDisplay = FString::Printf(TEXT("%s   (%s)"), *LockedEnemy->AssignedWord, *LockedEnemy->ChineseMeaning);
		const FVector2D LSz = MeasureVectorText(LockDisplay, 28, 1.5f, false);
		DrawVectorText(LockDisplay, W * 0.5f - LSz.X * 0.5f, BarY + 10.f * UiScale, 28, FLinearColor(1.0f, 0.92f, 0.35f, 1.0f), true, 1.5f, false);
	}
	else
	{
		const FString DisplayBuf = FString::Printf(TEXT("%s_"), *Buf);
		const FVector2D BufSz = MeasureVectorText(DisplayBuf, 32, 2.5f, true);
		DrawVectorText(DisplayBuf, W * 0.5f - BufSz.X * 0.5f, BarY + 9.f * UiScale, 32,
			bExactLocked ? FLinearColor(1.0f, 0.38f, 0.32f, 1.0f) : FLinearColor(1.0f, 0.96f, 0.78f, 1.0f), true, 2.5f, true);
	}

	const FString SubHint = bExactLocked
		? TEXT(">> 火控雷达已锁定并朗读！按【空格键】发射霹雳-15空空导弹！ <<")
		: (bIsPortraitLayout
			? TEXT("输入单词 + 按【发射/空格】开火  |  点击单词牌听发音")
			: TEXT("歼-20 平显火控：完整输入单词 + 按【空格键】发射导弹  |  点击单词牌可听发音"));
	const FVector2D HintSz = MeasureVectorText(SubHint, bIsPortraitLayout ? 11 : 12, 0.3f, false);
	DrawVectorText(SubHint, W * 0.5f - HintSz.X * 0.5f, BarY + BarH - (bIsPortraitLayout ? 26.f : 37.f) * UiScale, bIsPortraitLayout ? 11 : 12, FrameTint, true, 0.3f, false);

	if (!Buf.IsEmpty())
	{
		const FBox2D ActionBtn(FVector2D(BarX + BarW - 94.f * UiScale, BarY + 14.f * UiScale), FVector2D(BarX + BarW - 14.f * UiScale, BarY + 54.f * UiScale));
		const bool bHov = bHasMouse && ActionBtn.IsInside(MousePos);
		const FLinearColor BtnCol = bExactLocked ? FLinearColor(1.0f, 0.28f, 0.24f) : FLinearColor(0.88f, 0.74f, 0.25f);
		DrawBoxWithBorder(ActionBtn.Min.X, ActionBtn.Min.Y, ActionBtn.GetSize().X, ActionBtn.GetSize().Y,
			bHov ? FLinearColor(0.18f, 0.25f, 0.35f, 0.95f) : FLinearColor(0.05f, 0.09f, 0.14f, 0.92f), BtnCol, bHov ? 2.5f : 1.5f);
		const FString BtnLbl = bExactLocked ? TEXT("发射") : TEXT("清空");
		const FVector2D LblSz = MeasureVectorText(BtnLbl, 14, 0.f, false);
		DrawVectorText(BtnLbl, ActionBtn.GetCenter().X - LblSz.X * 0.5f, ActionBtn.GetCenter().Y - LblSz.Y * 0.5f, 14, FLinearColor::White, true, 0.f, false);
		RegisterButton(ActionBtn, [GM, bExactLocked]()
		{
			if (!GM) return;
			if (bExactLocked) GM->OnSpaceLaunchPressed();
			else GM->OnClearBufferPressed();
		});
	}

	ATypeceptorJetPawn* PlayerJet = GM->GetPlayerJet();
	const bool bIsFirstPerson = !PlayerJet || PlayerJet->IsFirstPersonView();
	const float PortraitBtnGap = 8.0f * UiScale;
	const float PortraitThirdW = (BarW - PortraitBtnGap * 2.0f) / 3.0f;

	// Camera View Toggle Button (1st Person Cockpit HUD <-> 3rd Person Chase View) + Virtual Keyboard Toggle Button
	{
		const float LeftColW = 148.0f * UiScale;
		const float LeftColX = BarX - LeftColW - 14.0f * UiScale;

		// 1) Camera Perspective Switch Button (Defaults to 1st-Person!)
		const float CamBtnW = bIsPortraitLayout ? PortraitThirdW : LeftColW;
		const float CamBtnH = bIsPortraitLayout ? (38.0f * UiScale) : (39.0f * UiScale);
		const float CamBtnX = bIsPortraitLayout ? (BarX + PortraitThirdW + PortraitBtnGap) : LeftColX;
		const float CamBtnY = bIsPortraitLayout ? (BarY - CamBtnH - 8.0f * UiScale) : (BarY + 6.0f * UiScale);
		const FBox2D CamBtnBox(FVector2D(CamBtnX, CamBtnY), FVector2D(CamBtnX + CamBtnW, CamBtnY + CamBtnH));
		const bool bCamHov = bHasMouse && CamBtnBox.IsInside(MousePos);

		const FLinearColor CamTone = bIsFirstPerson ? FLinearColor(0.26f, 0.98f, 0.78f) : FLinearColor(0.38f, 0.84f, 1.0f);
		const FLinearColor CamCol = bCamHov ? FLinearColor::White : CamTone;
		const FLinearColor CamBg = bCamHov
			? FLinearColor(0.14f, 0.28f, 0.34f, 0.96f)
			: FLinearColor(0.02f, 0.08f, 0.13f, 0.92f);

		DrawBoxWithBorder(CamBtnBox.Min.X, CamBtnBox.Min.Y, CamBtnW, CamBtnH, CamBg, CamCol, bCamHov ? 2.5f : 1.8f);
		const FString CamLbl = bIsPortraitLayout
			? (bIsFirstPerson ? TEXT("视角：第一人称") : TEXT("视角：第三人称"))
			: (bIsFirstPerson ? TEXT("视角：第一人称 (F1)") : TEXT("视角：第三人称 (F1)"));
		const FVector2D CamSz = MeasureVectorText(CamLbl, 12, 0.2f, false);
		DrawVectorText(CamLbl, CamBtnBox.GetCenter().X - CamSz.X * 0.5f, CamBtnBox.GetCenter().Y - CamSz.Y * 0.5f, 12, CamCol, true, 0.2f, false);

		RegisterButton(CamBtnBox, [GM]()
		{
			if (GM)
			{
				if (ATypeceptorJetPawn* Jet = GM->GetPlayerJet())
				{
					Jet->ToggleCameraView();
				}
			}
		});

		// 2) Virtual Keyboard Toggle Button
		const float KbBtnW = bIsPortraitLayout ? PortraitThirdW : LeftColW;
		const float KbBtnH = bIsPortraitLayout ? (38.0f * UiScale) : (39.0f * UiScale);
		const float KbBtnX = bIsPortraitLayout ? BarX : LeftColX;
		const float KbBtnY = bIsPortraitLayout ? (BarY - KbBtnH - 8.0f * UiScale) : (BarY + 6.0f * UiScale + 45.0f * UiScale);
		const FBox2D KbBtnBox(FVector2D(KbBtnX, KbBtnY), FVector2D(KbBtnX + KbBtnW, KbBtnY + KbBtnH));
		const bool bKbHovered = bHasMouse && KbBtnBox.IsInside(MousePos);

		const FLinearColor ActiveCol(0.24f, 0.92f, 1.0f);
		const FLinearColor OffCol(0.56f, 0.72f, 0.84f);
		const FLinearColor KbCol = bKbHovered ? FLinearColor::White : (bVirtualKeyboardEnabled ? ActiveCol : OffCol);
		const FLinearColor KbBg = bKbHovered
			? FLinearColor(0.14f, 0.24f, 0.34f, 0.96f)
			: (bVirtualKeyboardEnabled ? FLinearColor(0.02f, 0.08f, 0.14f, 0.92f) : FLinearColor(0.01f, 0.04f, 0.07f, 0.78f));

		DrawBoxWithBorder(KbBtnBox.Min.X, KbBtnBox.Min.Y, KbBtnW, KbBtnH, KbBg, KbCol, bKbHovered ? 2.5f : 1.8f);
		const FString KbLbl = bIsPortraitLayout
			? (bVirtualKeyboardEnabled ? TEXT("虚拟键盘：开") : TEXT("虚拟键盘：关"))
			: (bVirtualKeyboardEnabled ? TEXT("虚拟键盘：开 (F2)") : TEXT("虚拟键盘：关 (F2)"));
		const FVector2D KbSz = MeasureVectorText(KbLbl, 12, 0.2f, false);
		DrawVectorText(KbLbl, KbBtnBox.GetCenter().X - KbSz.X * 0.5f, KbBtnBox.GetCenter().Y - KbSz.Y * 0.5f, 12, KbCol, true, 0.2f, false);

		RegisterButton(KbBtnBox, [this]()
		{
			ToggleVirtualKeyboard();
		});
	}

	// Single Compact Realistic Emergency Countermeasure Pod (Flare ONLY — decoys incoming enemy missiles, never auto-kills fighters!)
	{
		const float PodW = bIsPortraitLayout ? PortraitThirdW : 148.0f * UiScale;
		const float PodH = bIsPortraitLayout ? 38.0f * UiScale : 84.0f * UiScale;
		const float PodX = bIsPortraitLayout ? (BarX + BarW - PodW) : (BarX + BarW + 14.0f * UiScale);
		const float PodY = bIsPortraitLayout ? (BarY - PodH - 8.0f * UiScale) : (BarY + 6.0f * UiScale);
		const bool bReady = GM->CanActivateSkill(ETypeceptorSkillId::Flare);
		const FBox2D PodBox(FVector2D(PodX, PodY), FVector2D(PodX + PodW, PodY + PodH));
		const bool bHovered = bReady && bHasMouse && PodBox.IsInside(MousePos);

		const FLinearColor ReadyCol(1.0f, 0.76f, 0.18f);
		const FLinearColor PodCol = bReady ? (bHovered ? FLinearColor::White : ReadyCol) : FLinearColor(0.42f, 0.48f, 0.54f, 0.55f);
		const FLinearColor BgCol = bHovered ? FLinearColor(0.16f, 0.22f, 0.28f, 0.96f) : FLinearColor(0.01f, 0.04f, 0.07f, bReady ? 0.90f : 0.58f);
		DrawBoxWithBorder(PodBox.Min.X, PodBox.Min.Y, PodW, PodH, BgCol, PodCol, bHovered ? 2.8f : (bReady ? 2.0f : 1.2f));

		if (bIsPortraitLayout)
		{
			const FString FlareLbl = bReady ? TEXT("热诱弹：就绪") : TEXT("热诱弹：充能");
			const FVector2D FlSz = MeasureVectorText(FlareLbl, 12, 0.2f, false);
			DrawVectorText(FlareLbl, PodBox.GetCenter().X - FlSz.X * 0.5f, PodBox.GetCenter().Y - FlSz.Y * 0.5f, 12, PodCol, true, 0.2f, false);
		}
		else
		{
			if (TexIconFlare)
			{
				const float IcSz = 42.0f * UiScale;
				Canvas->K2_DrawTexture(TexIconFlare, FVector2D(PodBox.Min.X + 6.f * UiScale, PodBox.Min.Y + 20.f * UiScale), FVector2D(IcSz, IcSz),
					FVector2D::ZeroVector, FVector2D::UnitVector, bReady ? ReadyCol : PodCol, BLEND_Translucent);
			}
			const FString CmdStr(TEXT("flare"));
			const int32 MatchLen = (bReady && !Buf.IsEmpty() && CmdStr.StartsWith(Buf, ESearchCase::IgnoreCase)) ? Buf.Len() : 0;
			DrawWordAndMeaningBadge(CmdStr, TEXT("应急热诱弹"), MatchLen, PodBox.Min.X + 94.f * UiScale, PodBox.Min.Y + 34.f * UiScale, 15, PodCol, false, false);

			const FString SubStr = bReady ? (bHovered ? TEXT("点击偏转导弹") : TEXT("防导弹已就绪")) : TEXT("仅应急防导弹");
			DrawVectorText(SubStr, PodBox.Min.X + 54.f * UiScale, PodBox.Min.Y + 62.f * UiScale, 11, PodCol, true, 0.f, false);
		}

		if (bReady)
		{
			RegisterButton(PodBox, [GM]()
			{
				if (GM) GM->TriggerSkillById(ETypeceptorSkillId::Flare);
			});
		}
	}
}

void ATypeceptorHUD::DrawVirtualKeyboard(ATypeceptorGameMode* GM, float W, float H, float KeyboardY, float KeyboardH, const FVector2D& MousePos, bool bHasMouse)
{
	if (!GM) return;

	const float SidePad = bIsPortraitLayout ? 10.0f * UiScale : FMath::Max(20.0f * UiScale, (W - 760.0f * UiScale) * 0.5f);
	const float KbW = W - SidePad * 2.0f;
	const float KbX = SidePad;

	DrawBoxWithBorder(KbX, KeyboardY, KbW, KeyboardH,
		FLinearColor(0.01f, 0.03f, 0.07f, 0.90f), FLinearColor(0.18f, 0.78f, 0.96f, 0.78f), 2.0f);

	const double NowSec = FPlatformTime::Seconds();
	const float InnerPadX = 8.0f * UiScale;
	const float InnerPadY = 8.0f * UiScale;
	const float RowGap = 6.0f * UiScale;
	const float KeyGap = 5.0f * UiScale;
	const float RowH = (KeyboardH - InnerPadY * 2.0f - RowGap * 3.0f) / 4.0f;
	const float UsableW = KbW - InnerPadX * 2.0f;

	const FString& Buf = GM->GetInputBuffer();
	const bool bExactLocked = (GM->FindExactLockedEnemy() != nullptr)
		|| (GM->GetGamePhase() == ETypeceptorGamePhase::GameOver && Buf.Equals(TEXT("retry"), ESearchCase::IgnoreCase))
		|| (Buf.Equals(TEXT("flare"), ESearchCase::IgnoreCase) && GM->CanActivateSkill(ETypeceptorSkillId::Flare));

	auto DrawKeyButton = [&](const FBox2D& Rect, const FString& Label, const FString& KeyId, const FLinearColor& BorderCol, const FLinearColor& FillBase, int32 FontPt, bool bBoldAscii, TFunction<void()> OnPress)
	{
		const bool bHov = bHasMouse && Rect.IsInside(MousePos);
		const bool bFlash = KeyId.Equals(LastPressedVirtualKey, ESearchCase::IgnoreCase) && ((NowSec - LastPressedVirtualKeyTime) < 0.14);
		const FLinearColor FillCol = bFlash
			? FLinearColor(0.24f, 0.62f, 0.85f, 0.98f)
			: (bHov ? FLinearColor(0.10f, 0.22f, 0.34f, 0.96f) : FillBase);
		const FLinearColor BrdCol = (bFlash || bHov) ? FLinearColor::White : BorderCol;

		DrawBoxWithBorder(Rect.Min.X, Rect.Min.Y, Rect.GetSize().X, Rect.GetSize().Y, FillCol, BrdCol, (bFlash || bHov) ? 2.4f : 1.5f);
		const FVector2D LblSz = MeasureVectorText(Label, FontPt, 0.f, bBoldAscii);
		DrawVectorText(Label, Rect.GetCenter().X - LblSz.X * 0.5f, Rect.GetCenter().Y - LblSz.Y * 0.5f,
			FontPt, bFlash ? FLinearColor::White : FLinearColor(0.94f, 0.98f, 1.0f), true, 0.f, bBoldAscii);

		RegisterButton(Rect, [this, KeyId, Fn = MoveTemp(OnPress)]()
		{
			LastPressedVirtualKey = KeyId;
			LastPressedVirtualKeyTime = FPlatformTime::Seconds();
			if (Fn) Fn();
		});
	};

	const FLinearColor AlphaFill(0.03f, 0.08f, 0.14f, 0.95f);
	const FLinearColor AlphaBorder(0.22f, 0.78f, 0.96f, 0.85f);
	const int32 AlphaPt = bIsPortraitLayout ? 20 : 18;

	// Row 1: Q W E R T Y U I O P (10 keys)
	{
		static const TCHAR* Row1 = TEXT("qwertyuiop");
		const int32 Count = 10;
		const float KeyW = (UsableW - KeyGap * (Count - 1)) / static_cast<float>(Count);
		const float Y = KeyboardY + InnerPadY;
		for (int32 i = 0; i < Count; ++i)
		{
			const TCHAR LowerCh = Row1[i];
			const TCHAR UpperCh = FChar::ToUpper(LowerCh);
			const float X = KbX + InnerPadX + i * (KeyW + KeyGap);
			const FString Lbl = FString::Chr(UpperCh);
			DrawKeyButton(FBox2D(FVector2D(X, Y), FVector2D(X + KeyW, Y + RowH)), Lbl, Lbl, AlphaBorder, AlphaFill, AlphaPt, true, [GM, UpperCh]()
			{
				if (GM) GM->OnAlphaKeyPressed(UpperCh);
			});
		}
	}

	// Row 2: A S D F G H J K L (9 keys, centered)
	{
		static const TCHAR* Row2 = TEXT("asdfghjkl");
		const int32 Count = 9;
		const float KeyW = (UsableW - KeyGap * 9.0f) / 10.0f;
		const float RowTotalW = Count * KeyW + (Count - 1) * KeyGap;
		const float StartX = KbX + InnerPadX + (UsableW - RowTotalW) * 0.5f;
		const float Y = KeyboardY + InnerPadY + (RowH + RowGap);
		for (int32 i = 0; i < Count; ++i)
		{
			const TCHAR LowerCh = Row2[i];
			const TCHAR UpperCh = FChar::ToUpper(LowerCh);
			const float X = StartX + i * (KeyW + KeyGap);
			const FString Lbl = FString::Chr(UpperCh);
			DrawKeyButton(FBox2D(FVector2D(X, Y), FVector2D(X + KeyW, Y + RowH)), Lbl, Lbl, AlphaBorder, AlphaFill, AlphaPt, true, [GM, UpperCh]()
			{
				if (GM) GM->OnAlphaKeyPressed(UpperCh);
			});
		}
	}

	// Row 3: Z X C V B N M + Backspace
	{
		static const TCHAR* Row3 = TEXT("zxcvbnm");
		const int32 AlphaCount = 7;
		const float UnitW = (UsableW - KeyGap * 9.0f) / 10.0f;
		const float BackW = UnitW * 1.9f + KeyGap;
		const float RowTotalW = AlphaCount * UnitW + (AlphaCount - 1) * KeyGap + KeyGap + BackW;
		const float StartX = KbX + InnerPadX + (UsableW - RowTotalW) * 0.5f;
		const float Y = KeyboardY + InnerPadY + 2.0f * (RowH + RowGap);

		for (int32 i = 0; i < AlphaCount; ++i)
		{
			const TCHAR LowerCh = Row3[i];
			const TCHAR UpperCh = FChar::ToUpper(LowerCh);
			const float X = StartX + i * (UnitW + KeyGap);
			const FString Lbl = FString::Chr(UpperCh);
			DrawKeyButton(FBox2D(FVector2D(X, Y), FVector2D(X + UnitW, Y + RowH)), Lbl, Lbl, AlphaBorder, AlphaFill, AlphaPt, true, [GM, UpperCh]()
			{
				if (GM) GM->OnAlphaKeyPressed(UpperCh);
			});
		}

		const float BackX = StartX + AlphaCount * (UnitW + KeyGap);
		DrawKeyButton(FBox2D(FVector2D(BackX, Y), FVector2D(BackX + BackW, Y + RowH)),
			TEXT("退格"), TEXT("BACKSPACE"), FLinearColor(0.95f, 0.72f, 0.22f, 0.90f), FLinearColor(0.08f, 0.06f, 0.03f, 0.95f), 15, false, [GM]()
			{
				if (GM) GM->OnBackspacePressed();
			});
	}

	// Row 4: Clear + Launch/Space + Hide Keyboard
	{
		const float Y = KeyboardY + InnerPadY + 3.0f * (RowH + RowGap);
		const float SideBtnW = FMath::Clamp(UsableW * 0.20f, 88.0f * UiScale, 145.0f * UiScale);
		const float SpaceW = UsableW - SideBtnW * 2.0f - KeyGap * 2.0f;

		const float ClearX = KbX + InnerPadX;
		DrawKeyButton(FBox2D(FVector2D(ClearX, Y), FVector2D(ClearX + SideBtnW, Y + RowH)),
			TEXT("清空"), TEXT("CLEAR"), FLinearColor(0.86f, 0.68f, 0.24f, 0.88f), FLinearColor(0.07f, 0.06f, 0.03f, 0.94f), 15, false, [GM]()
			{
				if (GM) GM->OnClearBufferPressed();
			});

		const float SpaceX = ClearX + SideBtnW + KeyGap;
		const FString SpaceLbl = bExactLocked ? TEXT("发射霹雳-15 导弹！") : TEXT("发射导弹  [ 空格 ]");
		const FLinearColor SpaceBorder = bExactLocked ? FLinearColor(1.0f, 0.30f, 0.24f, 1.0f) : FLinearColor(0.24f, 0.96f, 0.72f, 0.95f);
		const FLinearColor SpaceFill = bExactLocked ? FLinearColor(0.32f, 0.06f, 0.06f, 0.96f) : FLinearColor(0.03f, 0.14f, 0.12f, 0.95f);
		DrawKeyButton(FBox2D(FVector2D(SpaceX, Y), FVector2D(SpaceX + SpaceW, Y + RowH)),
			SpaceLbl, TEXT("SPACE"), SpaceBorder, SpaceFill, 17, false, [GM]()
			{
				if (GM) GM->OnSpaceLaunchPressed();
			});

		const float HideX = SpaceX + SpaceW + KeyGap;
		DrawKeyButton(FBox2D(FVector2D(HideX, Y), FVector2D(HideX + SideBtnW, Y + RowH)),
			TEXT("收起键盘"), TEXT("HIDE_KB"), FLinearColor(0.45f, 0.72f, 0.90f, 0.88f), FLinearColor(0.03f, 0.06f, 0.10f, 0.94f), 14, false, [this]()
			{
				SetVirtualKeyboardEnabled(false);
			});
	}
}

void ATypeceptorHUD::DrawUpgradeSelectionOverlay(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse)
{
	DrawRect(FLinearColor(0.01f, 0.03f, 0.07f, 0.84f), 0.f, 0.f, W, H);

	const FString Header = FString::Printf(TEXT("恭喜闯过第 %d 关！请选择一项战斗机强化改装"), GM->GetCurrentWave());
	const FVector2D HdrSz = MeasureVectorText(Header, 24, 0.5f, false);
	DrawVectorText(Header, W * 0.5f - HdrSz.X * 0.5f, H * 0.13f, 24, FLinearColor(0.25f, 0.96f, 1.0f), true, 0.5f, false);

	const FString SubHeader = TEXT("用鼠标直接点击任意卡片，或按键盘数字键【1】/【2】/【3】立即装备");
	const FVector2D SubHdrSz = MeasureVectorText(SubHeader, 15, 0.3f, false);
	DrawVectorText(SubHeader, W * 0.5f - SubHdrSz.X * 0.5f, H * 0.13f + HdrSz.Y + 8.f * UiScale, 15, FLinearColor(0.82f, 0.94f, 1.0f, 0.92f), true, 0.3f, false);

	static const TCHAR* OptionSlotNames[3] = { TEXT("改装方案一"), TEXT("改装方案二"), TEXT("改装方案三") };
	static const TCHAR* OptionBtnLabels[3] = { TEXT("点击装备  （按 1 键）"), TEXT("点击装备  （按 2 键）"), TEXT("点击装备  （按 3 键）") };
	static const FString Codes[3] = { TEXT("a"), TEXT("b"), TEXT("c") };

	const TArray<FTypeceptorUpgradeDef>& Offers = GM->GetOfferedUpgrades();
	const FString& Buf = GM->GetInputBuffer();

	if (bIsPortraitLayout)
	{
		const float CardW = FMath::Min(W - 44.0f * UiScale, 680.0f * UiScale);
		const float CardX = W * 0.5f - CardW * 0.5f;
		const float AvailTop = H * 0.13f + HdrSz.Y + SubHdrSz.Y + 28.0f * UiScale;
		const float AvailBottom = H - BottomReservedHeight - 16.0f * UiScale;
		const float GapY = 16.0f * UiScale;
		const float CardH = FMath::Clamp((AvailBottom - AvailTop - GapY * 2.0f) / 3.0f, 138.0f * UiScale, 200.0f * UiScale);

		for (int32 i = 0; i < Offers.Num() && i < 3; ++i)
		{
			const FTypeceptorUpgradeDef& Def = Offers[i];
			const float CY = AvailTop + i * (CardH + GapY);
			const FBox2D CardBox(FVector2D(CardX, CY), FVector2D(CardX + CardW, CY + CardH));
			const bool bHovered = bHasMouse && CardBox.IsInside(MousePos);
			const bool bExact = !Buf.IsEmpty() && Codes[i].Equals(Buf, ESearchCase::IgnoreCase);

			const FLinearColor BorderCol = (bExact || bHovered) ? FLinearColor(1.0f, 0.90f, 0.30f, 1.0f) : Def.ThemeColor;
			const FLinearColor BgCol = bHovered ? FLinearColor(0.08f, 0.17f, 0.28f, 0.97f) : FLinearColor(0.02f, 0.05f, 0.11f, 0.95f);
			DrawBoxWithBorder(CardX, CY, CardW, CardH, BgCol, BorderCol, (bExact || bHovered) ? 3.2f : 2.2f);

			const float IcSz = 68.0f * UiScale;
			UTexture2D* IconTex = CachedIconMap.FindRef(Def.IconAssetPath);
			if (!IconTex && !Def.IconAssetPath.IsEmpty())
			{
				IconTex = LoadObject<UTexture2D>(nullptr, *Def.IconAssetPath);
				if (IconTex) CachedIconMap.Add(Def.IconAssetPath, IconTex);
			}
			if (IconTex)
			{
				Canvas->K2_DrawTexture(IconTex, FVector2D(CardX + 18.f * UiScale, CY + CardH * 0.5f - IcSz * 0.5f), FVector2D(IcSz, IcSz),
					FVector2D::ZeroVector, FVector2D::UnitVector, Def.ThemeColor, BLEND_Translucent);
			}

			const float TextX = CardX + 102.0f * UiScale;
			const int32 CurRank = GM->GetUpgradeRank(Def.Id);
			const FString RankTag = (CurRank > 0)
				? FString::Printf(TEXT("%s · 升至 %d 级 · %s"), OptionSlotNames[i], CurRank + 1, *Def.Archetype)
				: FString::Printf(TEXT("%s · 新装备 · %s"), OptionSlotNames[i], *Def.Archetype);
			DrawVectorText(RankTag, TextX, CY + 14.f * UiScale, 12, BorderCol, true, 0.2f, false);
			DrawVectorText(Def.Title, TextX, CY + 36.f * UiScale, 19, FLinearColor::White, true, 0.4f, false);

			const TArray<FString> DescLines = WrapChineseDescription(Def.Description, 22);
			for (int32 LineIdx = 0; LineIdx < DescLines.Num() && LineIdx < 2; ++LineIdx)
			{
				DrawVectorText(DescLines[LineIdx], TextX, CY + (68.f + LineIdx * 22.f) * UiScale, 13, FLinearColor(0.88f, 0.95f, 1.0f), true, 0.2f, false);
			}

			const float BtnW = 132.0f * UiScale;
			const float BtnH = 40.0f * UiScale;
			const float BtnX = CardX + CardW - BtnW - 16.0f * UiScale;
			const float BtnY = CY + CardH - BtnH - 14.0f * UiScale;
			const FLinearColor BtnFill = (bHovered || bExact) ? FLinearColor(0.16f, 0.32f, 0.48f, 0.98f) : FLinearColor(0.04f, 0.10f, 0.18f, 0.95f);
			DrawBoxWithBorder(BtnX, BtnY, BtnW, BtnH, BtnFill, BorderCol, (bHovered || bExact) ? 2.6f : 1.6f);
			const FString ShortBtn = FString::Printf(TEXT("装备 (%d)"), i + 1);
			const FVector2D ShortSz = MeasureVectorText(ShortBtn, 14, 0.2f, false);
			DrawVectorText(ShortBtn, BtnX + BtnW * 0.5f - ShortSz.X * 0.5f, BtnY + BtnH * 0.5f - ShortSz.Y * 0.5f,
				14, (bHovered || bExact) ? FLinearColor(1.0f, 0.95f, 0.55f) : FLinearColor::White, true, 0.2f, false);

			const int32 CapturedIdx = i;
			RegisterButton(CardBox, [GM, CapturedIdx]()
			{
				if (GM) GM->SelectUpgradeByIndex(CapturedIdx);
			});
		}
		return;
	}

	const float CardW = 365.0f * UiScale;
	const float CardH = 325.0f * UiScale;
	const float Gap = 34.0f * UiScale;
	const float TotalW = CardW * 3.0f + Gap * 2.0f;
	const float StartX = W * 0.5f - TotalW * 0.5f;
	const float CardY = H * 0.23f;

	for (int32 i = 0; i < Offers.Num() && i < 3; ++i)
	{
		const FTypeceptorUpgradeDef& Def = Offers[i];
		const float CX = StartX + i * (CardW + Gap);
		const FBox2D CardBox(FVector2D(CX, CardY), FVector2D(CX + CardW, CardY + CardH));
		const bool bHovered = bHasMouse && CardBox.IsInside(MousePos);
		const bool bExact = !Buf.IsEmpty() && Codes[i].Equals(Buf, ESearchCase::IgnoreCase);

		const FLinearColor BorderCol = (bExact || bHovered) ? FLinearColor(1.0f, 0.90f, 0.30f, 1.0f) : Def.ThemeColor;
		const FLinearColor BgCol = bHovered ? FLinearColor(0.08f, 0.17f, 0.28f, 0.97f) : FLinearColor(0.02f, 0.05f, 0.11f, 0.95f);

		DrawBoxWithBorder(CX, CardY, CardW, CardH, BgCol, BorderCol, (bExact || bHovered) ? 3.5f : 2.4f);

		// Top slot & rank header in 100% pure Chinese!
		const int32 CurRank = GM->GetUpgradeRank(Def.Id);
		const FString RankTag = (CurRank > 0)
			? FString::Printf(TEXT("%s  ·  升至 %d 级"), OptionSlotNames[i], CurRank + 1)
			: FString::Printf(TEXT("%s  ·  新装备"), OptionSlotNames[i]);
		const FVector2D RankSz = MeasureVectorText(RankTag, 13, 0.3f, false);
		DrawVectorText(RankTag, CX + CardW * 0.5f - RankSz.X * 0.5f, CardY + 12.f * UiScale, 13, BorderCol, true, 0.3f, false);

		UTexture2D* IconTex = CachedIconMap.FindRef(Def.IconAssetPath);
		if (!IconTex && !Def.IconAssetPath.IsEmpty())
		{
			IconTex = LoadObject<UTexture2D>(nullptr, *Def.IconAssetPath);
			if (IconTex) CachedIconMap.Add(Def.IconAssetPath, IconTex);
		}
		if (IconTex)
		{
			const float IcSz = 74.0f * UiScale;
			Canvas->K2_DrawTexture(IconTex, FVector2D(CX + CardW * 0.5f - IcSz * 0.5f, CardY + 34.f * UiScale), FVector2D(IcSz, IcSz),
				FVector2D::ZeroVector, FVector2D::UnitVector, Def.ThemeColor, BLEND_Translucent);
		}

		const FVector2D ArchSz = MeasureVectorText(Def.Archetype, 14, 0.5f, false);
		DrawVectorText(Def.Archetype, CX + CardW * 0.5f - ArchSz.X * 0.5f, CardY + 114.f * UiScale, 14, Def.ThemeColor, true, 0.5f, false);

		const FVector2D TitleSz = MeasureVectorText(Def.Title, 21, 0.5f, false);
		DrawVectorText(Def.Title, CX + CardW * 0.5f - TitleSz.X * 0.5f, CardY + 139.f * UiScale, 21, FLinearColor::White, true, 0.5f, false);

		const TArray<FString> DescLines = WrapChineseDescription(Def.Description, 17);
		for (int32 LineIdx = 0; LineIdx < DescLines.Num() && LineIdx < 3; ++LineIdx)
		{
			const FVector2D LineSz = MeasureVectorText(DescLines[LineIdx], 14, 0.2f, false);
			DrawVectorText(DescLines[LineIdx], CX + CardW * 0.5f - LineSz.X * 0.5f, CardY + (182.f + LineIdx * 24.f) * UiScale,
				14, FLinearColor(0.88f, 0.95f, 1.0f), true, 0.2f, false);
		}

		// Pure Chinese bottom confirm button!
		const float BtnW = CardW - 48.0f * UiScale;
		const float BtnH = 44.0f * UiScale;
		const float BtnX = CX + 24.0f * UiScale;
		const float BtnY = CardY + CardH - BtnH - 16.0f * UiScale;
		const FLinearColor BtnFill = (bHovered || bExact)
			? FLinearColor(0.16f, 0.32f, 0.48f, 0.98f)
			: FLinearColor(0.04f, 0.10f, 0.18f, 0.95f);
		DrawBoxWithBorder(BtnX, BtnY, BtnW, BtnH, BtnFill, BorderCol, (bHovered || bExact) ? 2.8f : 1.8f);

		const FString BtnText(OptionBtnLabels[i]);
		const FVector2D BtnTxtSz = MeasureVectorText(BtnText, 15, 0.3f, false);
		DrawVectorText(BtnText, BtnX + BtnW * 0.5f - BtnTxtSz.X * 0.5f, BtnY + BtnH * 0.5f - BtnTxtSz.Y * 0.5f,
			15, (bHovered || bExact) ? FLinearColor(1.0f, 0.95f, 0.55f) : FLinearColor::White, true, 0.3f, false);

		const int32 CapturedIdx = i;
		RegisterButton(CardBox, [GM, CapturedIdx]()
		{
			if (GM) GM->SelectUpgradeByIndex(CapturedIdx);
		});
	}
}

void ATypeceptorHUD::DrawDebriefingOverlay(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse)
{
	DrawRect(FLinearColor(0.01f, 0.02f, 0.05f, 0.86f), 0.f, 0.f, W, H);

	const float BoxW = bIsPortraitLayout ? FMath::Min(W - 36.0f * UiScale, 740.0f * UiScale) : (780.0f * UiScale);
	const float BoxH = bIsPortraitLayout ? FMath::Min(H - TopReservedHeight - BottomReservedHeight - 24.0f * UiScale, 465.0f * UiScale) : (465.0f * UiScale);
	const float BX = W * 0.5f - BoxW * 0.5f;
	const float BY = bIsPortraitLayout ? (TopReservedHeight + 10.0f * UiScale) : (H * 0.13f);
	DrawBoxWithBorder(BX, BY, BoxW, BoxH, FLinearColor(0.02f, 0.05f, 0.09f, 0.96f), FLinearColor(0.20f, 0.88f, 1.0f, 0.90f), 2.5f);

	const FString Rank = (GM->GetAccuracyPercent() >= 92.f && GM->GetCurrentWave() >= 5) ? TEXT("S 级 - 王牌小飞行员！")
		: (GM->GetCurrentWave() >= 3 ? TEXT("A 级 - 优秀飞行员！") : TEXT("B 级 - 见习小飞行员（继续加油！）"));

	DrawVectorText(FString::Printf(TEXT("飞行训练成绩单   |   评级：%s"), *Rank), BX + 24.f * UiScale, BY + 18.f * UiScale, bIsPortraitLayout ? 17 : 20, FLinearColor(0.25f, 0.95f, 1.0f), true, 0.4f, false);
	DrawVectorText(FString::Printf(TEXT("闯过关卡：%d 关     击落敌机：%d 架     总得分：%d"), GM->GetCurrentWave(), GM->GetTotalKills(), GM->GetScore()),
		BX + 24.f * UiScale, BY + 56.f * UiScale, bIsPortraitLayout ? 14 : 16, FLinearColor::White, true, 0.f, false);
	DrawVectorText(FString::Printf(TEXT("打字速度：%.1f 词/分   最高：%.1f   准确率：%.1f%%   最高连击：x%d"),
		GM->GetLiveWPM(), GM->GetPeakWPM(), GM->GetAccuracyPercent(), GM->GetMaxComboCount()),
		BX + 24.f * UiScale, BY + 84.f * UiScale, bIsPortraitLayout ? 13 : 15, FLinearColor(0.30f, 1.0f, 0.72f), true, 0.f, false);

	DrawVectorText(TEXT("26 字母键位熟练度图（绿色 = 按键超准  |  红色 = 容易按错）："),
		BX + 24.f * UiScale, BY + 124.f * UiScale, bIsPortraitLayout ? 13 : 14, FLinearColor(0.75f, 0.88f, 1.0f), true, 0.f, false);

	static const TCHAR* Rows[3] = { TEXT("qwertyuiop"), TEXT("asdfghjkl"), TEXT("zxcvbnm") };
	const TMap<TCHAR, FTypeceptorKeyStat>& Stats = GM->GetKeyStats();
	const float KeyStep = FMath::Min(62.0f * UiScale, (BoxW - 64.0f * UiScale) / 10.0f);
	const float KeyBoxW = KeyStep - 8.0f * UiScale;
	const float KeyBoxH = FMath::Min(48.0f * UiScale, KeyBoxW * 0.92f);
	for (int32 r = 0; r < 3; ++r)
	{
		const FString RowStr(Rows[r]);
		const float RowTotalW = RowStr.Len() * KeyStep - 8.0f * UiScale;
		const float RowStart = BX + (BoxW - RowTotalW) * 0.5f;
		const float RowY = BY + 158.f * UiScale + r * (KeyBoxH + 8.0f * UiScale);
		for (int32 c = 0; c < RowStr.Len(); ++c)
		{
			const TCHAR LowerKey = RowStr[c];
			const TCHAR UpperKey = FChar::ToUpper(LowerKey);
			const FTypeceptorKeyStat Stat = Stats.FindRef(UpperKey);
			const int32 Total = Stat.TotalHits + Stat.TotalErrors;
			FLinearColor KeyCol(0.32f, 0.42f, 0.52f, 0.82f);
			if (Total > 0)
			{
				const float ErrRatio = FMath::Clamp(static_cast<float>(Stat.TotalErrors) / static_cast<float>(Total), 0.0f, 1.0f);
				KeyCol = FMath::Lerp(FLinearColor(0.18f, 0.96f, 0.58f, 1.0f), FLinearColor(1.0f, 0.22f, 0.22f, 1.0f), FMath::Sqrt(ErrRatio));
			}
			const float KX = RowStart + c * KeyStep;
			DrawBoxWithBorder(KX, RowY, KeyBoxW, KeyBoxH, FLinearColor(0.05f, 0.09f, 0.15f, 0.96f), KeyCol, 2.0f);
			const FString ChStr = FString::Chr(LowerKey);
			const FVector2D ChSz = MeasureVectorText(ChStr, bIsPortraitLayout ? 17 : 20, 0.f, true);
			DrawVectorText(ChStr, KX + KeyBoxW * 0.5f - ChSz.X * 0.5f, RowY + KeyBoxH * 0.5f - ChSz.Y * 0.5f, bIsPortraitLayout ? 17 : 20, KeyCol, true, 0.f, true);
		}
	}

	const FString& Buf = GM->GetInputBuffer();
	const int32 RetryMatch = (!Buf.IsEmpty() && FString(TEXT("retry")).StartsWith(Buf, ESearchCase::IgnoreCase)) ? Buf.Len() : 0;
	const FBox2D RetryBox(
		FVector2D(W * 0.5f - 180.f * UiScale, BY + BoxH - 76.f * UiScale),
		FVector2D(W * 0.5f + 180.f * UiScale, BY + BoxH - 14.f * UiScale));
	const bool bHov = bHasMouse && RetryBox.IsInside(MousePos);

	DrawWordAndMeaningBadge(TEXT("retry"), TEXT("点击再来一局"), RetryMatch, RetryBox.GetCenter().X, RetryBox.GetCenter().Y,
		22, FLinearColor(0.25f, 1.0f, 0.68f), false, true, bHov);
	RegisterButton(RetryBox, [GM]()
	{
		if (GM) GM->TriggerRetrySortie();
	});
}

void ATypeceptorHUD::DrawBoxWithBorder(float X, float Y, float Width, float Height, const FLinearColor& FillCol, const FLinearColor& BorderCol, float BorderThickness)
{
	// Recessed display glass with short index marks. Keep a full edge on small keys.
	const float Edge = FMath::Clamp(BorderThickness * 0.7f, 1.f, 2.f);
	const float Index = FMath::Min(Width * 0.18f, 24.f * UiScale);
	const FLinearColor Glass(FillCol.R * 0.62f, FillCol.G * 0.49f, FillCol.B * 0.44f, FillCol.A);
	FLinearColor Rim = BorderCol;
	Rim.A *= (Width < 80.f * UiScale ? 0.7f : 0.34f);
	DrawRect(Glass, X, Y, Width, Height);
	DrawRect(Rim, X, Y, Width, 1.f);
	DrawRect(Rim, X, Y + Height - 1.f, Width, 1.f);
	DrawRect(Rim, X, Y, 1.f, Height);
	DrawRect(Rim, X + Width - 1.f, Y, 1.f, Height);
	DrawRect(BorderCol, X, Y, Index, Edge);
	DrawRect(BorderCol, X + Width - Index, Y, Index, Edge);
}

void ATypeceptorHUD::DrawWordAndMeaningBadge(
	const FString& EnglishWord,
	const FString& ChineseMeaning,
	int32 MatchedLen,
	float CenterX,
	float CenterY,
	int32 WordPointSize,
	const FLinearColor& AccentCol,
	bool bJammed,
	bool bDrawPlate,
	bool bHovered,
	FBox2D* OutPlateBounds)
{
	if (!Canvas || EnglishWord.IsEmpty()) return;

	FString DisplayWord = EnglishWord;
	if (bJammed && DisplayWord.Len() >= 4)
	{
		const int32 GlitchIdx = 1 + (static_cast<int32>(GetWorld()->GetTimeSeconds() * 5.0f) % (DisplayWord.Len() - 2));
		if ((static_cast<int32>(GetWorld()->GetTimeSeconds() * 7.0f) % 2) == 0)
		{
			DisplayWord[GlitchIdx] = TEXT('_');
		}
	}

	// Detect if DisplayWord contains non-ASCII Chinese text (e.g. "护盾保护中") so DroidSansFallback renders it cleanly!
	bool bPureAsciiWord = true;
	for (TCHAR Ch : DisplayWord)
	{
		if (Ch > 127)
		{
			bPureAsciiWord = false;
			break;
		}
	}

	const float Spacing = bPureAsciiWord ? 2.0f : 0.5f;
	const FVector2D WordSz = MeasureVectorText(DisplayWord, WordPointSize, Spacing, bPureAsciiWord);
	const int32 CnPt = FMath::Max(12, FMath::RoundToInt(WordPointSize * 0.50f));
	const FVector2D CnSz = ChineseMeaning.IsEmpty() ? FVector2D::ZeroVector : MeasureVectorText(ChineseMeaning, CnPt, 0.5f, false);

	const float InnerGap = (CnSz.Y > 0.f) ? (4.0f * UiScale) : 0.0f;
	const float ContentW = FMath::Max(WordSz.X, CnSz.X);
	const float ContentH = WordSz.Y + InnerGap + CnSz.Y;

	const float PadX = 16.0f * UiScale;
	const float PadY = 7.0f * UiScale;
	const FBox2D PlateRect(
		FVector2D(CenterX - ContentW * 0.5f - PadX, CenterY - ContentH * 0.5f - PadY),
		FVector2D(CenterX + ContentW * 0.5f + PadX, CenterY + ContentH * 0.5f + PadY));

	if (OutPlateBounds)
	{
		*OutPlateBounds = PlateRect;
	}

	if (bDrawPlate)
	{
		const FLinearColor BgCol = bHovered
			? FLinearColor(0.10f, 0.22f, 0.35f, 0.96f)
			: FLinearColor(0.008f, 0.023f, 0.042f, 0.81f);
		const FLinearColor BrdCol = bHovered ? FLinearColor::White : AccentCol;
		DrawBoxWithBorder(PlateRect.Min.X, PlateRect.Min.Y, PlateRect.GetSize().X, PlateRect.GetSize().Y,
			BgCol, BrdCol, (MatchedLen > 0 || bHovered) ? 2.8f : 1.9f);
	}

	const float WordStartX = CenterX - WordSz.X * 0.5f;
	const float WordStartY = CenterY - ContentH * 0.5f;

	MatchedLen = FMath::Clamp(MatchedLen, 0, DisplayWord.Len());
	if (MatchedLen > 0)
	{
		const FString Prefix = DisplayWord.Left(MatchedLen);
		const FString Rest = DisplayWord.Mid(MatchedLen);
		const FVector2D PrefixSz = MeasureVectorText(Prefix, WordPointSize, Spacing, bPureAsciiWord);

		DrawRect(FLinearColor(0.05f, 0.75f, 1.0f, 0.42f), WordStartX - 4.f, WordStartY - 1.f, PrefixSz.X + 6.f, WordSz.Y + 2.f);
		DrawRect(FLinearColor(0.20f, 0.98f, 1.0f, 1.0f), WordStartX - 4.f, WordStartY + WordSz.Y + 1.f, PrefixSz.X + 6.f, 3.0f);

		DrawVectorText(Prefix, WordStartX, WordStartY, WordPointSize, FLinearColor::White, true, Spacing, bPureAsciiWord);
		if (!Rest.IsEmpty())
		{
			DrawVectorText(Rest, WordStartX + PrefixSz.X + Spacing * UiScale, WordStartY, WordPointSize, FMath::Lerp(AccentCol, FLinearColor::White, 0.28f), true, Spacing, bPureAsciiWord);
		}
	}
	else
	{
		const FLinearColor ReadableCol = bJammed
			? FLinearColor(0.92f, 0.58f, 1.0f, 1.0f)
			: FMath::Lerp(AccentCol, FLinearColor::White, 0.35f);
		DrawVectorText(DisplayWord, WordStartX, WordStartY, WordPointSize, ReadableCol, true, Spacing, bPureAsciiWord);
	}

	if (!ChineseMeaning.IsEmpty())
	{
		const float CnX = CenterX - CnSz.X * 0.5f;
		const float CnY = WordStartY + WordSz.Y + InnerGap;
		const FLinearColor CnCol = (MatchedLen >= DisplayWord.Len())
			? FLinearColor(1.0f, 0.90f, 0.45f, 1.0f)
			: FLinearColor(0.88f, 0.94f, 1.0f, 0.95f);
		DrawVectorText(ChineseMeaning, CnX, CnY, CnPt, CnCol, true, 0.5f, false);
	}
}
