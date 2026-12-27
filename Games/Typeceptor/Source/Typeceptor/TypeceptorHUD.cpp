#include "TypeceptorHUD.h"
#include "TypeceptorGameMode.h"
#include "TypeceptorEnemy.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Fonts/FontMeasure.h"

ATypeceptorHUD::ATypeceptorHUD()
{
}

void ATypeceptorHUD::BeginPlay()
{
	Super::BeginPlay();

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
	Item.bOutlined = bOutline;
	Item.OutlineColor = FLinearColor(0.0f, 0.0f, 0.0f, Col.A);
	Item.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, Col.A * 0.9f), FVector2D(2.0f, 2.0f));
	Canvas->DrawItem(Item);
}

void ATypeceptorHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GetWorld()) return;

	FrameButtons.Reset();

	ATypeceptorGameMode* GM = GetWorld()->GetAuthGameMode<ATypeceptorGameMode>();
	if (!GM) return;

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	UiScale = FMath::Clamp(W / 1440.0f, 0.88f, 1.45f);

	FVector2D MousePos(-9999.f, -9999.f);
	bool bHasMouse = false;
	if (APlayerController* PC = GetOwningPlayerController())
	{
		float MX = 0.f, MY = 0.f;
		if (PC->GetMousePosition(MX, MY))
		{
			MousePos = FVector2D(MX, MY);
			bHasMouse = true;
		}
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

	DrawBottomFireControlDeck(GM, W, H, MousePos, bHasMouse);

	if (GM->GetStatusBannerAlpha() > 0.01f && !GM->GetStatusBannerText().IsEmpty())
	{
		const float Alpha = GM->GetStatusBannerAlpha();
		FLinearColor Col = GM->GetStatusBannerColor();
		Col.A = Alpha;
		const FVector2D TxtSz = MeasureVectorText(GM->GetStatusBannerText(), 17, 0.5f, false);
		const float BX = W * 0.5f - TxtSz.X * 0.5f - 24.f;
		const float BY = 78.0f * UiScale;
		DrawBoxWithBorder(BX, BY, TxtSz.X + 48.f, TxtSz.Y + 18.f, FLinearColor(0.01f, 0.03f, 0.07f, 0.90f * Alpha), Col, 2.0f);
		DrawVectorText(GM->GetStatusBannerText(), W * 0.5f - TxtSz.X * 0.5f, BY + 9.f, 17, Col, true, 0.5f, false);
	}
}

void ATypeceptorHUD::DrawTopTelemetryBar(ATypeceptorGameMode* GM, float W, float H)
{
	const float Pad = 20.0f * UiScale;
	const float PanelW = 315.0f * UiScale;
	const float PanelH = 78.0f * UiScale;

	DrawBoxWithBorder(Pad, 16.f, PanelW, PanelH, FLinearColor(0.01f, 0.04f, 0.08f, 0.88f), FLinearColor(0.15f, 0.80f, 1.0f, 0.80f), 2.0f);

	const float HullPct = FMath::Clamp(GM->GetPlayerHull() / FMath::Max(1.0f, GM->GetMaxPlayerHull()), 0.0f, 1.0f);
	const FLinearColor HullCol = (HullPct > 0.40f) ? FLinearColor(0.20f, 1.0f, 0.65f) : FLinearColor(1.0f, 0.25f, 0.20f);
	DrawVectorText(FString::Printf(TEXT("战机护盾  %.0f / %.0f"), GM->GetPlayerHull(), GM->GetMaxPlayerHull()), Pad + 14.f, 20.f, 13, HullCol, true, 0.f, false);
	DrawRect(FLinearColor(0.08f, 0.12f, 0.18f, 0.9f), Pad + 14.f, 41.f * UiScale, PanelW - 28.f, 11.f * UiScale);
	DrawRect(HullCol, Pad + 14.f, 41.f * UiScale, (PanelW - 28.f) * HullPct, 11.f * UiScale);

	const float EnPct = FMath::Clamp(GM->GetTacticalEnergy() / 100.0f, 0.0f, 1.0f);
	DrawVectorText(FString::Printf(TEXT("技能能量  %.0f%%"), GM->GetTacticalEnergy()), Pad + 14.f, 55.f * UiScale, 12, FLinearColor(0.35f, 0.94f, 1.0f), true, 0.f, false);
	DrawRect(FLinearColor(0.08f, 0.12f, 0.18f, 0.9f), Pad + 14.f, 74.f * UiScale, PanelW - 28.f, 9.f * UiScale);
	DrawRect(FLinearColor(0.10f, 0.88f, 1.0f), Pad + 14.f, 74.f * UiScale, (PanelW - 28.f) * EnPct, 9.f * UiScale);

	const FString WaveStr = (GM->GetCurrentWave() % 5 == 0 && GM->GetCurrentWave() > 0)
		? FString::Printf(TEXT("第 %d 关 [空中母舰 Boss]   |   得分 %d"), GM->GetCurrentWave(), GM->GetScore())
		: FString::Printf(TEXT("第 %d 关   |   得分 %d"), GM->GetCurrentWave(), GM->GetScore());
	const FVector2D WaveSz = MeasureVectorText(WaveStr, 17, 0.5f, false);
	DrawBoxWithBorder(W * 0.5f - WaveSz.X * 0.5f - 26.f, 16.f, WaveSz.X + 52.f, WaveSz.Y + 20.f,
		FLinearColor(0.01f, 0.04f, 0.08f, 0.88f), FLinearColor(0.20f, 0.90f, 1.0f, 0.85f), 2.0f);
	DrawVectorText(WaveStr, W * 0.5f - WaveSz.X * 0.5f, 25.f, 17, FLinearColor(0.94f, 0.98f, 1.0f), true, 0.5f, false);

	const float RX = W - PanelW - Pad;
	DrawBoxWithBorder(RX, 16.f, PanelW, PanelH, FLinearColor(0.01f, 0.04f, 0.08f, 0.88f), FLinearColor(0.15f, 0.80f, 1.0f, 0.80f), 2.0f);
	DrawVectorText(FString::Printf(TEXT("打字速度: %.0f WPM   准确率: %.0f%%"), GM->GetLiveWPM(), GM->GetAccuracyPercent()), RX + 14.f, 23.f, 14, FLinearColor(0.25f, 1.0f, 0.72f), true, 0.f, false);
	const FLinearColor ComboCol = (GM->GetComboCount() >= 5) ? FLinearColor(1.0f, 0.78f, 0.15f) : FLinearColor(0.84f, 0.93f, 1.0f);
	DrawVectorText(FString::Printf(TEXT("连击: x%d   |   已消灭: %d"), GM->GetComboCount(), GM->GetTotalKills()), RX + 14.f, 52.f * UiScale, 14, ComboCol, true, 0.f, false);
}

void ATypeceptorHUD::DrawEnemyTargetsAndWarnings(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC) return;

	const bool bJammed = GM->IsEWJammerActive();
	const FString& Buffer = GM->GetInputBuffer();
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 12.0f);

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

		const bool bOnScreen = bProjBody
			&& BodyScreen.X >= 36.f && BodyScreen.X <= W - 36.f
			&& BodyScreen.Y >= 56.f && BodyScreen.Y <= H - 96.f;

		if (!bOnScreen)
		{
			if (!Enemy->bMissileInbound && !Enemy->bCoreProtectedByParts)
			{
				const FVector2D Clamped(
					FMath::Clamp(BodyScreen.X, 95.0f, W - 95.0f),
					FMath::Clamp(BodyScreen.Y, 125.0f, H - 175.0f));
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
		Entry.LabelCenter = FVector2D(
			FMath::Clamp(BodyScreen.X, Entry.EstPlateSize.X * 0.55f + 16.f, W - Entry.EstPlateSize.X * 0.55f - 16.f),
			FMath::Clamp(RawY, 108.0f * UiScale, H - 160.0f * UiScale));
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
					OnScreenTargets[i].LabelCenter.Y = FMath::Max(104.f * UiScale, OnScreenTargets[i].LabelCenter.Y - Push);
					OnScreenTargets[j].LabelCenter.Y = FMath::Min(H - 154.f * UiScale, OnScreenTargets[j].LabelCenter.Y + Push);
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
			LineCol.A *= 0.65f;
			Draw2DLine(LineStart.X, LineStart.Y, LineEnd.X, LineEnd.Y, LineCol.ToFColor(true));
		}

		if (Enemy->bCoreProtectedByParts)
		{
			DrawWordAndMeaningBadge(TEXT("shield"), FString::Printf(TEXT("先击破 %d 个子部件"), Enemy->AliveSubPartCount),
				0, T.LabelCenter.X, T.LabelCenter.Y, 20, FLinearColor(1.0f, 0.48f, 0.20f, 0.92f), false, true);
		}
		else if (T.LockState == ETypeceptorLockState::Inbound)
		{
			DrawWordAndMeaningBadge(Enemy->AssignedWord, TEXT("导弹追踪中..."),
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

			// Clicking a word badge with the mouse reads the English word pronunciation aloud as a learning aid!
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
	const float BarW = 580.0f * UiScale;
	const float BarH = 96.0f * UiScale;
	const float BarX = W * 0.5f - BarW * 0.5f;
	const float BarY = H - BarH - 16.0f * UiScale;

	ATypeceptorEnemy* LockedEnemy = GM->FindExactLockedEnemy();
	bool bExactLocked = (LockedEnemy != nullptr);

	if (!bExactLocked && !Buf.IsEmpty())
	{
		if ((Buf.Equals(TEXT("flare"), ESearchCase::IgnoreCase) && GM->CanActivateSkill(ETypeceptorSkillId::Flare)) ||
			(Buf.Equals(TEXT("focus"), ESearchCase::IgnoreCase) && GM->CanActivateSkill(ETypeceptorSkillId::Focus)) ||
			(Buf.Equals(TEXT("repair"), ESearchCase::IgnoreCase) && GM->CanActivateSkill(ETypeceptorSkillId::Repair)) ||
			(Buf.Equals(TEXT("salvo"), ESearchCase::IgnoreCase) && GM->CanActivateSkill(ETypeceptorSkillId::Salvo)) ||
			(GM->GetGamePhase() == ETypeceptorGamePhase::Upgrading && (Buf.Equals(TEXT("a")) || Buf.Equals(TEXT("b")) || Buf.Equals(TEXT("c")))) ||
			(GM->GetGamePhase() == ETypeceptorGamePhase::GameOver && Buf.Equals(TEXT("retry"), ESearchCase::IgnoreCase)))
		{
			bExactLocked = true;
		}
	}

	const FLinearColor FrameTint = bExactLocked
		? FLinearColor(1.0f, 0.25f, 0.25f, 1.0f)
		: (Buf.IsEmpty() ? FLinearColor(0.18f, 0.90f, 1.0f, 0.92f) : FLinearColor(1.0f, 0.78f, 0.16f, 0.98f));

	DrawBoxWithBorder(BarX, BarY, BarW, BarH, FLinearColor(0.01f, 0.03f, 0.07f, 0.92f), FrameTint, 2.5f);
	if (TexCenterFcsBar)
	{
		Canvas->K2_DrawTexture(TexCenterFcsBar, FVector2D(BarX, BarY), FVector2D(BarW, BarH),
			FVector2D::ZeroVector, FVector2D::UnitVector, FrameTint, BLEND_Translucent);
	}

	if (Buf.IsEmpty())
	{
		const FString Prompt = TEXT("拼写飞机上的小写单词...");
		const FVector2D PSz = MeasureVectorText(Prompt, 20, 0.5f, false);
		DrawVectorText(Prompt, W * 0.5f - PSz.X * 0.5f, BarY + 15.f * UiScale, 20, FLinearColor(0.60f, 0.86f, 0.96f, 0.88f), true, 0.5f, false);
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
		? TEXT(">> 单词已锁定并朗读！按【空格键】发射导弹！ <<")
		: TEXT("键盘输入单词 + 按【空格键】发射导弹   |   鼠标点击单词牌可听发音");
	const FVector2D HintSz = MeasureVectorText(SubHint, 12, 0.3f, false);
	DrawVectorText(SubHint, W * 0.5f - HintSz.X * 0.5f, BarY + BarH - 31.f * UiScale, 12, FrameTint, true, 0.3f, false);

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

	// 4 Interactive Lowercase + Chinese Skill Pods
	const float PodW = 136.0f * UiScale;
	const float PodH = 84.0f * UiScale;
	const float Gap = 10.0f * UiScale;
	struct FSkillSlotInfo
	{
		ETypeceptorSkillId Id;
		const TCHAR* Code;
		const TCHAR* CnName;
		UTexture2D* Icon;
		FLinearColor Col;
		float OffsetX;
	};
	const FSkillSlotInfo Slots[4] = {
		{ ETypeceptorSkillId::Flare,  TEXT("flare"),  TEXT("热诱弹"), TexIconFlare,  FLinearColor(1.0f, 0.76f, 0.14f), BarX - (PodW * 2 + Gap * 2) },
		{ ETypeceptorSkillId::Focus,  TEXT("focus"),  TEXT("慢动作"), TexIconFocus,  FLinearColor(0.12f, 1.0f, 0.70f), BarX - (PodW + Gap) },
		{ ETypeceptorSkillId::Repair, TEXT("repair"), TEXT("修护盾"), TexIconRepair, FLinearColor(0.22f, 1.0f, 0.45f), BarX + BarW + Gap },
		{ ETypeceptorSkillId::Salvo,  TEXT("salvo"),  TEXT("全齐射"), TexIconSalvo,  FLinearColor(0.15f, 0.90f, 1.0f), BarX + BarW + PodW + Gap * 2 }
	};

	for (const FSkillSlotInfo& S : Slots)
	{
		const bool bReady = GM->CanActivateSkill(S.Id);
		const FBox2D PodBox(FVector2D(S.OffsetX, BarY + 6.f * UiScale), FVector2D(S.OffsetX + PodW, BarY + 6.f * UiScale + PodH));
		const bool bHovered = bReady && bHasMouse && PodBox.IsInside(MousePos);

		const FLinearColor PodCol = bReady ? (bHovered ? FLinearColor::White : S.Col) : FLinearColor(0.42f, 0.50f, 0.58f, 0.55f);
		const FLinearColor BgCol = bHovered ? FLinearColor(0.12f, 0.22f, 0.34f, 0.96f) : FLinearColor(0.01f, 0.04f, 0.08f, bReady ? 0.90f : 0.60f);
		DrawBoxWithBorder(PodBox.Min.X, PodBox.Min.Y, PodW, PodH, BgCol, PodCol, bHovered ? 3.0f : (bReady ? 2.2f : 1.2f));

		if (S.Icon)
		{
			const float IcSz = 46.0f * UiScale;
			Canvas->K2_DrawTexture(S.Icon, FVector2D(PodBox.Min.X + 6.f * UiScale, PodBox.Min.Y + 18.f * UiScale), FVector2D(IcSz, IcSz),
				FVector2D::ZeroVector, FVector2D::UnitVector, bReady ? S.Col : PodCol, BLEND_Translucent);
		}
		const FString CmdStr = S.Code;
		const int32 MatchLen = (bReady && !Buf.IsEmpty() && CmdStr.StartsWith(Buf, ESearchCase::IgnoreCase)) ? Buf.Len() : 0;
		DrawWordAndMeaningBadge(CmdStr, S.CnName, MatchLen, PodBox.Min.X + 90.f * UiScale, PodBox.Min.Y + 34.f * UiScale, 16, PodCol, false, false);

		const FString SubStr = bReady ? (bHovered ? TEXT("点击释放") : TEXT("已就绪")) : FString::Printf(TEXT("%d 能量"), GM->GetSkillEnergyCost(S.Id));
		DrawVectorText(SubStr, PodBox.Min.X + 62.f * UiScale, PodBox.Min.Y + 62.f * UiScale, 11, PodCol, true, 0.f, false);

		if (bReady)
		{
			const ETypeceptorSkillId CapturedSkill = S.Id;
			RegisterButton(PodBox, [GM, CapturedSkill]()
			{
				if (GM) GM->TriggerSkillById(CapturedSkill);
			});
		}
	}
}

void ATypeceptorHUD::DrawUpgradeSelectionOverlay(ATypeceptorGameMode* GM, float W, float H, const FVector2D& MousePos, bool bHasMouse)
{
	DrawRect(FLinearColor(0.01f, 0.03f, 0.07f, 0.80f), 0.f, 0.f, W, H);

	const FString Header = FString::Printf(TEXT("恭喜通过第 %d 关！请选择一项战机升级（鼠标直接点击卡片，或输入 a / b / c + 空格）"), GM->GetCurrentWave());
	const FVector2D HdrSz = MeasureVectorText(Header, 20, 0.5f, false);
	DrawVectorText(Header, W * 0.5f - HdrSz.X * 0.5f, H * 0.16f, 20, FLinearColor(0.25f, 0.95f, 1.0f), true, 0.5f, false);

	static const FString Codes[3] = { TEXT("a"), TEXT("b"), TEXT("c") };
	const TArray<FTypeceptorUpgradeDef>& Offers = GM->GetOfferedUpgrades();
	const FString& Buf = GM->GetInputBuffer();

	const float CardW = 350.0f * UiScale;
	const float CardH = 285.0f * UiScale;
	const float Gap = 32.0f * UiScale;
	const float TotalW = CardW * 3.0f + Gap * 2.0f;
	const float StartX = W * 0.5f - TotalW * 0.5f;
	const float CardY = H * 0.25f;

	for (int32 i = 0; i < Offers.Num() && i < 3; ++i)
	{
		const FTypeceptorUpgradeDef& Def = Offers[i];
		const FString& Code = Codes[i];
		const float CX = StartX + i * (CardW + Gap);
		const FBox2D CardBox(FVector2D(CX, CardY), FVector2D(CX + CardW, CardY + CardH));
		const bool bHovered = bHasMouse && CardBox.IsInside(MousePos);

		const bool bExact = !Buf.IsEmpty() && Code.Equals(Buf, ESearchCase::IgnoreCase);
		const int32 MatchLen = bExact ? 1 : 0;
		const FLinearColor BorderCol = (bExact || bHovered) ? FLinearColor(1.0f, 0.92f, 0.35f, 1.0f) : Def.ThemeColor;
		const FLinearColor BgCol = bHovered ? FLinearColor(0.08f, 0.16f, 0.26f, 0.96f) : FLinearColor(0.02f, 0.05f, 0.10f, 0.94f);

		DrawBoxWithBorder(CX, CardY, CardW, CardH, BgCol, BorderCol, (bExact || bHovered) ? 3.5f : 2.2f);

		UTexture2D* IconTex = CachedIconMap.FindRef(Def.IconAssetPath);
		if (!IconTex && !Def.IconAssetPath.IsEmpty())
		{
			IconTex = LoadObject<UTexture2D>(nullptr, *Def.IconAssetPath);
			if (IconTex) CachedIconMap.Add(Def.IconAssetPath, IconTex);
		}
		if (IconTex)
		{
			const float IcSz = 74.0f * UiScale;
			Canvas->K2_DrawTexture(IconTex, FVector2D(CX + CardW * 0.5f - IcSz * 0.5f, CardY + 16.f * UiScale), FVector2D(IcSz, IcSz),
				FVector2D::ZeroVector, FVector2D::UnitVector, Def.ThemeColor, BLEND_Translucent);
		}

		const FVector2D ArchSz = MeasureVectorText(Def.Archetype, 14, 0.5f, false);
		DrawVectorText(Def.Archetype, CX + CardW * 0.5f - ArchSz.X * 0.5f, CardY + 95.f * UiScale, 14, Def.ThemeColor, true, 0.5f, false);

		const FVector2D TitleSz = MeasureVectorText(Def.Title, 20, 0.5f, false);
		DrawVectorText(Def.Title, CX + CardW * 0.5f - TitleSz.X * 0.5f, CardY + 118.f * UiScale, 20, FLinearColor::White, true, 0.5f, false);

		FString Line1 = Def.Description, Line2;
		if (Def.Description.Len() > 16)
		{
			Line1 = Def.Description.Left(16);
			Line2 = Def.Description.Mid(16);
		}
		DrawVectorText(Line1, CX + 22.f * UiScale, CardY + 158.f * UiScale, 14, FLinearColor(0.86f, 0.94f, 1.0f), true, 0.f, false);
		if (!Line2.IsEmpty())
		{
			DrawVectorText(Line2, CX + 22.f * UiScale, CardY + 182.f * UiScale, 14, FLinearColor(0.86f, 0.94f, 1.0f), true, 0.f, false);
		}

		DrawWordAndMeaningBadge(Code, TEXT("点击选择"), MatchLen, CX + CardW * 0.5f, CardY + CardH - 42.f * UiScale, 22, BorderCol, false, true, bHovered);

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

	const float BoxW = 780.0f * UiScale;
	const float BoxH = 465.0f * UiScale;
	const float BX = W * 0.5f - BoxW * 0.5f;
	const float BY = H * 0.13f;
	DrawBoxWithBorder(BX, BY, BoxW, BoxH, FLinearColor(0.02f, 0.05f, 0.09f, 0.96f), FLinearColor(0.20f, 0.88f, 1.0f, 0.90f), 2.5f);

	const FString Rank = (GM->GetAccuracyPercent() >= 92.f && GM->GetCurrentWave() >= 5) ? TEXT("S 级 - 王牌小飞行员！")
		: (GM->GetCurrentWave() >= 3 ? TEXT("A 级 - 优秀飞行员！") : TEXT("B 级 - 见习小飞行员（继续加油！）"));

	DrawVectorText(FString::Printf(TEXT("飞行训练成绩单   |   评级：%s"), *Rank), BX + 28.f, BY + 20.f, 20, FLinearColor(0.25f, 0.95f, 1.0f), true, 0.5f, false);
	DrawVectorText(FString::Printf(TEXT("闯过关卡：%d 关     击落敌机：%d 架     总得分：%d"), GM->GetCurrentWave(), GM->GetTotalKills(), GM->GetScore()),
		BX + 28.f, BY + 62.f * UiScale, 16, FLinearColor::White, true, 0.f, false);
	DrawVectorText(FString::Printf(TEXT("打字速度：%.1f WPM     最高速度：%.1f WPM     准确率：%.1f%%     最高连击：x%d"),
		GM->GetLiveWPM(), GM->GetPeakWPM(), GM->GetAccuracyPercent(), GM->GetMaxComboCount()),
		BX + 28.f, BY + 92.f * UiScale, 15, FLinearColor(0.30f, 1.0f, 0.72f), true, 0.f, false);

	DrawVectorText(TEXT("26 字母键位熟练度图（绿色 = 按键超准  |  红色 = 容易按错，多加练习）："),
		BX + 28.f, BY + 138.f * UiScale, 14, FLinearColor(0.75f, 0.88f, 1.0f), true, 0.f, false);

	static const TCHAR* Rows[3] = { TEXT("qwertyuiop"), TEXT("asdfghjkl"), TEXT("zxcvbnm") };
	const TMap<TCHAR, FTypeceptorKeyStat>& Stats = GM->GetKeyStats();
	for (int32 r = 0; r < 3; ++r)
	{
		const FString RowStr(Rows[r]);
		const float RowStart = BX + (72.f + r * 28.f) * UiScale;
		const float RowY = BY + (174.f + r * 56.f) * UiScale;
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
			const float KX = RowStart + c * 62.f * UiScale;
			DrawBoxWithBorder(KX, RowY, 52.f * UiScale, 48.f * UiScale, FLinearColor(0.05f, 0.09f, 0.15f, 0.96f), KeyCol, 2.0f);
			const FString ChStr = FString::Chr(LowerKey);
			const FVector2D ChSz = MeasureVectorText(ChStr, 20, 0.f, true);
			DrawVectorText(ChStr, KX + 26.f * UiScale - ChSz.X * 0.5f, RowY + 24.f * UiScale - ChSz.Y * 0.5f, 20, KeyCol, true, 0.f, true);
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
	DrawRect(FillCol, X, Y, Width, Height);
	DrawRect(BorderCol, X, Y, Width, BorderThickness);
	DrawRect(BorderCol, X, Y + Height - BorderThickness, Width, BorderThickness);
	DrawRect(BorderCol, X, Y, BorderThickness, Height);
	DrawRect(BorderCol, X + Width - BorderThickness, Y, BorderThickness, Height);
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

	const float Spacing = 2.0f;
	const FVector2D WordSz = MeasureVectorText(DisplayWord, WordPointSize, Spacing, true);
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
			: FLinearColor(0.01f, 0.03f, 0.08f, 0.92f);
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
		const FVector2D PrefixSz = MeasureVectorText(Prefix, WordPointSize, Spacing, true);

		DrawRect(FLinearColor(0.05f, 0.75f, 1.0f, 0.42f), WordStartX - 4.f, WordStartY - 1.f, PrefixSz.X + 6.f, WordSz.Y + 2.f);
		DrawRect(FLinearColor(0.20f, 0.98f, 1.0f, 1.0f), WordStartX - 4.f, WordStartY + WordSz.Y + 1.f, PrefixSz.X + 6.f, 3.0f);

		DrawVectorText(Prefix, WordStartX, WordStartY, WordPointSize, FLinearColor::White, true, Spacing, true);
		if (!Rest.IsEmpty())
		{
			DrawVectorText(Rest, WordStartX + PrefixSz.X + Spacing * UiScale, WordStartY, WordPointSize, FMath::Lerp(AccentCol, FLinearColor::White, 0.28f), true, Spacing, true);
		}
	}
	else
	{
		const FLinearColor ReadableCol = bJammed
			? FLinearColor(0.92f, 0.58f, 1.0f, 1.0f)
			: FMath::Lerp(AccentCol, FLinearColor::White, 0.35f);
		DrawVectorText(DisplayWord, WordStartX, WordStartY, WordPointSize, ReadableCol, true, Spacing, true);
	}

	// Draw Chinese meaning cleanly on the second line for word memorization!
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
