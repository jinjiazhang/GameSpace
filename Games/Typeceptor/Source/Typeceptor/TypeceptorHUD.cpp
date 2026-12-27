#include "TypeceptorHUD.h"
#include "TypeceptorGameMode.h"
#include "TypeceptorEnemy.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"

ATypeceptorHUD::ATypeceptorHUD()
{
}

void ATypeceptorHUD::BeginPlay()
{
	Super::BeginPlay();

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

void ATypeceptorHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GetWorld()) return;

	ATypeceptorGameMode* GM = GetWorld()->GetAuthGameMode<ATypeceptorGameMode>();
	if (!GM) return;

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;

	DrawTopTelemetryBar(GM, W, H);

	if (GM->GetGamePhase() == ETypeceptorGamePhase::Combat)
	{
		DrawEnemyTargetsAndWarnings(GM, W, H);
	}
	else if (GM->GetGamePhase() == ETypeceptorGamePhase::Upgrading)
	{
		DrawUpgradeSelectionOverlay(GM, W, H);
	}
	else if (GM->GetGamePhase() == ETypeceptorGamePhase::GameOver)
	{
		DrawDebriefingOverlay(GM, W, H);
	}

	DrawBottomFireControlDeck(GM, W, H);

	// Tactical center-top banner alerts
	if (GM->GetStatusBannerAlpha() > 0.01f && !GM->GetStatusBannerText().IsEmpty())
	{
		const float Alpha = GM->GetStatusBannerAlpha();
		FLinearColor Col = GM->GetStatusBannerColor();
		Col.A = Alpha;
		const FVector2D TxtSz = MeasureTextSize(GM->GetStatusBannerText(), 1.35f);
		DrawBoxWithBorder(W * 0.5f - TxtSz.X * 0.5f - 22.f, H * 0.135f - 8.f, TxtSz.X + 44.f, TxtSz.Y + 16.f,
			FLinearColor(0.02f, 0.05f, 0.09f, 0.72f * Alpha), Col, 1.5f);

		UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
		if (Font)
		{
			FCanvasTextItem Item(FVector2D(W * 0.5f - TxtSz.X * 0.5f, H * 0.135f), FText::FromString(GM->GetStatusBannerText()), Font, Col);
			Item.Scale = FVector2D(1.35f, 1.35f);
			Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, Alpha));
			Canvas->DrawItem(Item);
		}
	}
}

void ATypeceptorHUD::DrawTopTelemetryBar(ATypeceptorGameMode* GM, float W, float H)
{
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (!Font) return;

	// Left: Hull Shield & Tactical Energy Bars
	const float LeftX = 28.0f;
	const float TopY = 22.0f;
	DrawBoxWithBorder(LeftX, TopY, 310.0f, 76.0f, FLinearColor(0.02f, 0.05f, 0.09f, 0.72f), FLinearColor(0.12f, 0.75f, 0.95f, 0.65f), 1.5f);

	const float HullPct = FMath::Clamp(GM->GetPlayerHull() / FMath::Max(1.0f, GM->GetMaxPlayerHull()), 0.0f, 1.0f);
	const FLinearColor HullCol = (HullPct > 0.45f) ? FLinearColor(0.15f, 0.95f, 0.62f, 0.95f) : FLinearColor(1.0f, 0.22f, 0.18f, 0.95f);
	DrawRect(FLinearColor(0.08f, 0.12f, 0.16f, 0.85f), LeftX + 14.f, TopY + 26.f, 282.f, 12.f);
	DrawRect(HullCol, LeftX + 14.f, TopY + 26.f, 282.f * HullPct, 12.f);

	FCanvasTextItem HullTxt(FVector2D(LeftX + 14.f, TopY + 6.f),
		FText::FromString(FString::Printf(TEXT("AEGIS HULL  %.0f / %.0f"), GM->GetPlayerHull(), GM->GetMaxPlayerHull())), Font, HullCol);
	HullTxt.Scale = FVector2D(0.95f, 0.95f);
	Canvas->DrawItem(HullTxt);

	const float EnergyPct = FMath::Clamp(GM->GetTacticalEnergy() / 100.0f, 0.0f, 1.0f);
	DrawRect(FLinearColor(0.08f, 0.12f, 0.16f, 0.85f), LeftX + 14.f, TopY + 56.f, 282.f, 10.f);
	DrawRect(FLinearColor(0.10f, 0.88f, 1.0f, 0.95f), LeftX + 14.f, TopY + 56.f, 282.f * EnergyPct, 10.f);

	FCanvasTextItem EnTxt(FVector2D(LeftX + 14.f, TopY + 40.f),
		FText::FromString(FString::Printf(TEXT("AVIONICS ENERGY  %.0f%%"), GM->GetTacticalEnergy())), Font, FLinearColor(0.35f, 0.92f, 1.0f));
	EnTxt.Scale = FVector2D(0.85f, 0.85f);
	Canvas->DrawItem(EnTxt);

	// Center: Wave & Score Badge
	const FString WaveStr = (GM->GetCurrentWave() % 5 == 0 && GM->GetCurrentWave() > 0)
		? FString::Printf(TEXT("WAVE %02d [BOSS]   |   SCORE %06d"), GM->GetCurrentWave(), GM->GetScore())
		: FString::Printf(TEXT("SORTIE WAVE %02d   |   SCORE %06d"), GM->GetCurrentWave(), GM->GetScore());
	const FVector2D WaveSz = MeasureTextSize(WaveStr, 1.20f);
	DrawBoxWithBorder(W * 0.5f - WaveSz.X * 0.5f - 24.f, TopY, WaveSz.X + 48.f, 44.f,
		FLinearColor(0.02f, 0.05f, 0.09f, 0.72f), FLinearColor(0.15f, 0.88f, 1.0f, 0.7f), 1.5f);
	FCanvasTextItem WaveItem(FVector2D(W * 0.5f - WaveSz.X * 0.5f, TopY + 10.f), FText::FromString(WaveStr), Font, FLinearColor(0.85f, 0.97f, 1.0f));
	WaveItem.Scale = FVector2D(1.20f, 1.20f);
	Canvas->DrawItem(WaveItem);

	// Right: Typing Telemetry (Live WPM, Accuracy, Ace Combo)
	const float RightW = 300.0f;
	const float RightX = W - RightW - 28.0f;
	DrawBoxWithBorder(RightX, TopY, RightW, 76.0f, FLinearColor(0.02f, 0.05f, 0.09f, 0.72f), FLinearColor(0.12f, 0.75f, 0.95f, 0.65f), 1.5f);

	FCanvasTextItem WpmItem(FVector2D(RightX + 16.f, TopY + 10.f),
		FText::FromString(FString::Printf(TEXT("WPM: %.0f   |   ACC: %.1f%%"), GM->GetLiveWPM(), GM->GetAccuracyPercent())),
		Font, FLinearColor(0.25f, 1.0f, 0.72f));
	WpmItem.Scale = FVector2D(1.05f, 1.05f);
	Canvas->DrawItem(WpmItem);

	const FLinearColor ComboCol = (GM->GetComboCount() >= 10) ? FLinearColor(1.0f, 0.76f, 0.15f) : FLinearColor(0.75f, 0.88f, 1.0f);
	FCanvasTextItem ComboItem(FVector2D(RightX + 16.f, TopY + 42.f),
		FText::FromString(FString::Printf(TEXT("ACE COMBO: x%d   |   KILLS: %d"), GM->GetComboCount(), GM->GetTotalKills())),
		Font, ComboCol);
	ComboItem.Scale = FVector2D(1.0f, 1.0f);
	Canvas->DrawItem(ComboItem);
}

void ATypeceptorHUD::DrawEnemyTargetsAndWarnings(ATypeceptorGameMode* GM, float W, float H)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC) return;

	const bool bJammed = GM->IsEWJammerActive();
	const FString& Buffer = GM->GetInputBuffer();
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 14.0f);

	for (const ATypeceptorEnemy* Enemy : GM->GetActiveEnemies())
	{
		if (!IsValid(Enemy)) continue;

		const FVector AnchorWorld = Enemy->GetHudWorldAnchor();
		FVector2D ScreenPos;
		const bool bOnScreen = PC->ProjectWorldLocationToScreen(AnchorWorld, ScreenPos, true)
			&& ScreenPos.X >= 30.f && ScreenPos.X <= W - 30.f && ScreenPos.Y >= 40.f && ScreenPos.Y <= H - 80.f;

		if (!bOnScreen)
		{
			// Draw off-screen RWR Warning Arrow for urgent Incoming Missiles & close targets!
			if (Enemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile || !Enemy->bMissileInbound)
			{
				const FVector2D Clamped(
					FMath::Clamp(ScreenPos.X, 64.0f, W - 64.0f),
					FMath::Clamp(ScreenPos.Y, 96.0f, H - 140.0f));
				const FLinearColor WarnCol = (Enemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
					? FLinearColor(1.0f, 0.18f, 0.12f, 0.65f + 0.35f * Pulse)
					: FLinearColor(0.20f, 0.90f, 0.65f, 0.55f);

				if (TexMissileWarn)
				{
					Canvas->K2_DrawTexture(TexMissileWarn, Clamped - FVector2D(24.f, 24.f), FVector2D(48.f, 48.f),
						FVector2D::ZeroVector, FVector2D::UnitVector, WarnCol, BLEND_Translucent);
				}
				DrawHighlightedWord(Enemy->AssignedWord, 0, Clamped.X, Clamped.Y + 28.f, 0.95f, WarnCol, false);
			}
			continue;
		}

		// Determine 4-state FCS lock visual
		const ETypeceptorLockState LockState = GM->EvaluateEnemyLockState(Enemy);
		FLinearColor ReticleCol(0.20f, 1.0f, 0.55f, 0.85f);
		UTexture2D* ReticleTex = TexReticleScan;
		float ReticleSize = 68.0f;
		int32 MatchedChars = 0;

		if (Enemy->EnemyKind == ETypeceptorEnemyKind::HeavyGunship || Enemy->EnemyKind == ETypeceptorEnemyKind::EWJammer
			|| Enemy->EnemyKind == ETypeceptorEnemyKind::ArsenalBoss || Enemy->EnemyKind == ETypeceptorEnemyKind::BossSubPart)
		{
			ReticleTex = TexReticleHex ? TexReticleHex : TexReticleScan;
			ReticleSize = 84.0f;
			if (Enemy->EnemyKind == ETypeceptorEnemyKind::EWJammer)
			{
				ReticleCol = FLinearColor(0.82f, 0.25f, 1.0f, 0.92f);
			}
		}

		if (Enemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile && LockState == ETypeceptorLockState::Scanning)
		{
			ReticleCol = FLinearColor(1.0f, 0.28f, 0.12f, 0.75f + 0.25f * Pulse);
			ReticleSize = 64.0f + 8.0f * Pulse;
		}

		switch (LockState)
		{
		case ETypeceptorLockState::Matching:
			ReticleCol = FLinearColor(1.0f, 0.72f, 0.12f, 0.96f);
			if (TexReticleMatch) ReticleTex = TexReticleMatch;
			ReticleSize = 76.0f;
			MatchedChars = Buffer.Len();
			break;

		case ETypeceptorLockState::Locked:
			ReticleCol = FLinearColor(1.0f, 0.16f, 0.16f, 1.0f);
			if (TexReticleLock) ReticleTex = TexReticleLock;
			ReticleSize = 82.0f - 8.0f * Pulse; // Crisp Fox-2 deadlock pulse!
			MatchedChars = Enemy->AssignedWord.Len();
			break;

		case ETypeceptorLockState::Inbound:
			ReticleCol = FLinearColor(0.45f, 0.54f, 0.62f, 0.50f);
			ReticleSize = 56.0f;
			break;

		default:
			break;
		}

		// Project 3D enemy body center for the reticle & place word label cleanly above it
		FVector2D BodyScreen = ScreenPos;
		PC->ProjectWorldLocationToScreen(Enemy->GetActorLocation(), BodyScreen, true);

		if (ReticleTex)
		{
			Canvas->K2_DrawTexture(
				ReticleTex,
				BodyScreen - FVector2D(ReticleSize * 0.5f, ReticleSize * 0.5f),
				FVector2D(ReticleSize, ReticleSize),
				FVector2D::ZeroVector,
				FVector2D::UnitVector,
				ReticleCol,
				BLEND_Translucent);
		}

		// Word Plate Label
		const float LabelY = FMath::Min(ScreenPos.Y, BodyScreen.Y - ReticleSize * 0.52f) - 14.0f;
		if (Enemy->bCoreProtectedByParts)
		{
			DrawHighlightedWord(FString::Printf(TEXT("[SHIELDED: %d PARTS]"), Enemy->AliveSubPartCount), 0, BodyScreen.X, LabelY, 1.0f, FLinearColor(1.0f, 0.45f, 0.2f, 0.85f), false);
		}
		else if (LockState == ETypeceptorLockState::Inbound)
		{
			DrawHighlightedWord(TEXT("[FOX-2 INBOUND]"), 0, BodyScreen.X, LabelY, 0.92f, ReticleCol, false);
		}
		else
		{
			const bool bApplyJamToThis = bJammed && (Enemy->EnemyKind != ETypeceptorEnemyKind::EWJammer)
				&& (Enemy->EnemyKind != ETypeceptorEnemyKind::IncomingMissile)
				&& (LockState == ETypeceptorLockState::Scanning);
			const float WordScale = (LockState == ETypeceptorLockState::Locked) ? 1.45f : ((Enemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile) ? 1.35f : 1.22f);
			DrawHighlightedWord(Enemy->AssignedWord, MatchedChars, BodyScreen.X, LabelY, WordScale, ReticleCol, bApplyJamToThis);

			// Multi-stage shield pips for HeavyGunship / ArsenalBoss
			if (Enemy->RemainingStages > 1)
			{
				for (int32 s = 0; s < Enemy->RemainingStages; ++s)
				{
					DrawRect(FLinearColor(1.0f, 0.72f, 0.15f, 0.95f), BodyScreen.X - (Enemy->RemainingStages * 9.f) + s * 18.f, LabelY - 18.f, 14.f, 4.f);
				}
			}
		}
	}
}

void ATypeceptorHUD::DrawBottomFireControlDeck(ATypeceptorGameMode* GM, float W, float H)
{
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (!Font) return;

	const FString& Buf = GM->GetInputBuffer();
	const float BarW = 540.0f;
	const float BarH = 88.0f;
	const float BarX = W * 0.5f - BarW * 0.5f;
	const float BarY = H - BarH - 24.0f;

	// Determine whether current buffer is an exact Fox-2 deadlock
	bool bExactLocked = false;
	for (const ATypeceptorEnemy* E : GM->GetActiveEnemies())
	{
		if (IsValid(E) && !E->bMissileInbound && !E->bCoreProtectedByParts && !Buf.IsEmpty() && E->AssignedWord.Equals(Buf, ESearchCase::IgnoreCase))
		{
			bExactLocked = true;
			break;
		}
	}
	if (!Buf.IsEmpty())
	{
		if ((Buf.Equals(TEXT("FLARE")) && GM->CanActivateSkill(ETypeceptorSkillId::Flare)) ||
			(Buf.Equals(TEXT("FOCUS")) && GM->CanActivateSkill(ETypeceptorSkillId::Focus)) ||
			(Buf.Equals(TEXT("REPAIR")) && GM->CanActivateSkill(ETypeceptorSkillId::Repair)) ||
			(Buf.Equals(TEXT("SALVO")) && GM->CanActivateSkill(ETypeceptorSkillId::Salvo)) ||
			(GM->GetGamePhase() == ETypeceptorGamePhase::Upgrading && (Buf.Equals(TEXT("ALPHA")) || Buf.Equals(TEXT("BRAVO")) || Buf.Equals(TEXT("CHARLIE")))) ||
			(GM->GetGamePhase() == ETypeceptorGamePhase::GameOver && Buf.Equals(TEXT("RETRY"))))
		{
			bExactLocked = true;
		}
	}

	const FLinearColor FrameTint = bExactLocked
		? FLinearColor(1.0f, 0.20f, 0.20f, 1.0f)
		: (Buf.IsEmpty() ? FLinearColor(0.15f, 0.88f, 1.0f, 0.85f) : FLinearColor(1.0f, 0.74f, 0.15f, 0.95f));

	if (TexCenterFcsBar)
	{
		Canvas->K2_DrawTexture(TexCenterFcsBar, FVector2D(BarX, BarY), FVector2D(BarW, BarH),
			FVector2D::ZeroVector, FVector2D::UnitVector, FrameTint, BLEND_Translucent);
	}
	else
	{
		DrawBoxWithBorder(BarX, BarY, BarW, BarH, FLinearColor(0.02f, 0.05f, 0.09f, 0.82f), FrameTint, 2.0f);
	}

	// Display typed characters inside FCS bar
	const FString DisplayBuf = Buf.IsEmpty() ? TEXT("TYPE TARGET WORD...") : FString::Printf(TEXT("> %s_ <"), *Buf);
	const FLinearColor TextCol = Buf.IsEmpty() ? FLinearColor(0.45f, 0.72f, 0.82f, 0.65f) : (bExactLocked ? FLinearColor(1.0f, 0.30f, 0.25f, 1.0f) : FLinearColor(1.0f, 0.95f, 0.75f, 1.0f));
	const float Scale = Buf.IsEmpty() ? 1.15f : 1.75f;
	const FVector2D BufSz = MeasureTextSize(DisplayBuf, Scale);

	FCanvasTextItem BufItem(FVector2D(W * 0.5f - BufSz.X * 0.5f, BarY + 18.0f), FText::FromString(DisplayBuf), Font, TextCol);
	BufItem.Scale = FVector2D(Scale, Scale);
	BufItem.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(BufItem);

	const FString SubHint = bExactLocked
		? TEXT("[ TARGET LOCKED  >>  PRESS SPACEBAR TO LAUNCH FOX-2! ]")
		: TEXT("[ A-Z: LOCK TARGET   |   SPACE: LAUNCH   |   TAB: CLEAR ]");
	const FVector2D HintSz = MeasureTextSize(SubHint, 0.85f);
	FCanvasTextItem HintItem(FVector2D(W * 0.5f - HintSz.X * 0.5f, BarY + BarH - 22.0f), FText::FromString(SubHint), Font, FrameTint);
	HintItem.Scale = FVector2D(0.85f, 0.85f);
	Canvas->DrawItem(HintItem);

	// Draw 4 Pure-Keyboard Tactical Call-in Skill Pods flanking the FCS bar (2 Left, 2 Right)
	struct FSkillSlotInfo
	{
		ETypeceptorSkillId Id;
		const TCHAR* Code;
		UTexture2D* Icon;
		FLinearColor Col;
		float OffsetX;
	};
	const FSkillSlotInfo Slots[4] = {
		{ ETypeceptorSkillId::Flare,  TEXT("FLARE"),  TexIconFlare,  FLinearColor(1.0f, 0.75f, 0.12f), BarX - 270.0f },
		{ ETypeceptorSkillId::Focus,  TEXT("FOCUS"),  TexIconFocus,  FLinearColor(0.10f, 1.0f, 0.68f), BarX - 134.0f },
		{ ETypeceptorSkillId::Repair, TEXT("REPAIR"), TexIconRepair, FLinearColor(0.20f, 1.0f, 0.42f), BarX + BarW + 14.0f },
		{ ETypeceptorSkillId::Salvo,  TEXT("SALVO"),  TexIconSalvo,  FLinearColor(0.10f, 0.88f, 1.0f), BarX + BarW + 150.0f }
	};

	for (const FSkillSlotInfo& S : Slots)
	{
		const bool bReady = GM->CanActivateSkill(S.Id);
		const FLinearColor PodCol = bReady ? S.Col : FLinearColor(0.32f, 0.38f, 0.44f, 0.45f);
		DrawBoxWithBorder(S.OffsetX, BarY + 6.f, 120.f, 76.f, FLinearColor(0.02f, 0.05f, 0.09f, bReady ? 0.80f : 0.45f), PodCol, bReady ? 2.0f : 1.0f);
		if (S.Icon)
		{
			Canvas->K2_DrawTexture(S.Icon, FVector2D(S.OffsetX + 6.f, BarY + 18.f), FVector2D(46.f, 46.f),
				FVector2D::ZeroVector, FVector2D::UnitVector, PodCol, BLEND_Translucent);
		}
		const FString CmdStr = S.Code;
		const int32 MatchLen = (bReady && !Buf.IsEmpty() && CmdStr.StartsWith(Buf, ESearchCase::IgnoreCase)) ? Buf.Len() : 0;
		DrawHighlightedWord(CmdStr, MatchLen, S.OffsetX + 80.f, BarY + 30.f, 0.98f, PodCol, false);

		FCanvasTextItem CostItem(FVector2D(S.OffsetX + 56.f, BarY + 54.f),
			FText::FromString(bReady ? TEXT("READY") : FString::Printf(TEXT("%d EN"), GM->GetSkillEnergyCost(S.Id))), Font, PodCol);
		CostItem.Scale = FVector2D(0.76f, 0.76f);
		Canvas->DrawItem(CostItem);
	}
}

void ATypeceptorHUD::DrawUpgradeSelectionOverlay(ATypeceptorGameMode* GM, float W, float H)
{
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (!Font) return;

	DrawRect(FLinearColor(0.01f, 0.03f, 0.07f, 0.68f), 0.f, 0.f, W, H);

	const FString Header = FString::Printf(TEXT("WAVE %d CLEARED  -  SELECT AVIONICS AUGMENTATION (TYPE CODEWORD + SPACE)"), GM->GetCurrentWave());
	const FVector2D HdrSz = MeasureTextSize(Header, 1.35f);
	FCanvasTextItem HdrItem(FVector2D(W * 0.5f - HdrSz.X * 0.5f, H * 0.19f), FText::FromString(Header), Font, FLinearColor(0.25f, 0.95f, 1.0f));
	HdrItem.Scale = FVector2D(1.35f, 1.35f);
	HdrItem.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(HdrItem);

	static const FString Codes[3] = { TEXT("ALPHA"), TEXT("BRAVO"), TEXT("CHARLIE") };
	const TArray<FTypeceptorUpgradeDef>& Offers = GM->GetOfferedUpgrades();
	const FString& Buf = GM->GetInputBuffer();

	const float CardW = 330.0f;
	const float CardH = 260.0f;
	const float Gap = 34.0f;
	const float TotalW = CardW * 3.0f + Gap * 2.0f;
	const float StartX = W * 0.5f - TotalW * 0.5f;
	const float CardY = H * 0.28f;

	for (int32 i = 0; i < Offers.Num() && i < 3; ++i)
	{
		const FTypeceptorUpgradeDef& Def = Offers[i];
		const FString& Code = Codes[i];
		const float CX = StartX + i * (CardW + Gap);

		const bool bExact = !Buf.IsEmpty() && Code.Equals(Buf, ESearchCase::IgnoreCase);
		const int32 MatchLen = (!Buf.IsEmpty() && Code.StartsWith(Buf, ESearchCase::IgnoreCase)) ? Buf.Len() : 0;
		const FLinearColor BorderCol = bExact ? FLinearColor(1.0f, 0.25f, 0.25f, 1.0f) : Def.ThemeColor;

		DrawBoxWithBorder(CX, CardY, CardW, CardH, FLinearColor(0.03f, 0.06f, 0.11f, 0.92f), BorderCol, bExact ? 3.0f : 1.8f);

		UTexture2D* IconTex = CachedIconMap.FindRef(Def.IconAssetPath);
		if (!IconTex && !Def.IconAssetPath.IsEmpty())
		{
			IconTex = LoadObject<UTexture2D>(nullptr, *Def.IconAssetPath);
			if (IconTex) CachedIconMap.Add(Def.IconAssetPath, IconTex);
		}
		if (IconTex)
		{
			Canvas->K2_DrawTexture(IconTex, FVector2D(CX + CardW * 0.5f - 36.f, CardY + 18.f), FVector2D(72.f, 72.f),
				FVector2D::ZeroVector, FVector2D::UnitVector, Def.ThemeColor, BLEND_Translucent);
		}

		const FVector2D ArchSz = MeasureTextSize(Def.Archetype, 0.85f);
		FCanvasTextItem ArchIt(FVector2D(CX + CardW * 0.5f - ArchSz.X * 0.5f, CardY + 96.f), FText::FromString(Def.Archetype), Font, Def.ThemeColor);
		ArchIt.Scale = FVector2D(0.85f, 0.85f);
		Canvas->DrawItem(ArchIt);

		const FVector2D TitleSz = MeasureTextSize(Def.Title, 1.15f);
		FCanvasTextItem TitleIt(FVector2D(CX + CardW * 0.5f - TitleSz.X * 0.5f, CardY + 118.f), FText::FromString(Def.Title), Font, FLinearColor::White);
		TitleIt.Scale = FVector2D(1.15f, 1.15f);
		Canvas->DrawItem(TitleIt);

		FCanvasTextItem DescIt(FVector2D(CX + 18.f, CardY + 154.f), FText::FromString(Def.Description), Font, FLinearColor(0.78f, 0.86f, 0.94f));
		DescIt.Scale = FVector2D(0.86f, 0.86f);
		Canvas->DrawItem(DescIt);

		DrawBoxWithBorder(CX + 50.f, CardY + CardH - 54.f, CardW - 100.f, 38.f, FLinearColor(0.05f, 0.10f, 0.16f, 0.95f), BorderCol, 1.5f);
		DrawHighlightedWord(Code, MatchLen, CX + CardW * 0.5f, CardY + CardH - 35.f, 1.35f, BorderCol, false);
	}
}

void ATypeceptorHUD::DrawDebriefingOverlay(ATypeceptorGameMode* GM, float W, float H)
{
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (!Font) return;

	DrawRect(FLinearColor(0.01f, 0.02f, 0.05f, 0.84f), 0.f, 0.f, W, H);

	const float BoxW = 760.0f;
	const float BoxH = 440.0f;
	const float BX = W * 0.5f - BoxW * 0.5f;
	const float BY = H * 0.14f;
	DrawBoxWithBorder(BX, BY, BoxW, BoxH, FLinearColor(0.03f, 0.06f, 0.10f, 0.95f), FLinearColor(0.20f, 0.88f, 1.0f, 0.85f), 2.0f);

	const FString Rank = (GM->GetPeakWPM() >= 75.f && GM->GetAccuracyPercent() >= 95.f) ? TEXT("S - SKY ACE")
		: (GM->GetPeakWPM() >= 55.f ? TEXT("A - TOP GUN") : (GM->GetCurrentWave() >= 4 ? TEXT("B - VETERAN PILOT") : TEXT("C - FLIGHT CADET")));

	FCanvasTextItem Title(FVector2D(BX + 28.f, BY + 22.f),
		FText::FromString(FString::Printf(TEXT("BLACKBOX FLIGHT DEBRIEFING   |   RANK: %s"), *Rank)), Font, FLinearColor(0.25f, 0.95f, 1.0f));
	Title.Scale = FVector2D(1.35f, 1.35f);
	Canvas->DrawItem(Title);

	const FString Summary = FString::Printf(
		TEXT("WAVES SURVIVED: %d     TOTAL KILLS: %d     FINAL SCORE: %d\nAVG WPM: %.1f     PEAK WPM: %.1f     ACCURACY: %.1f%%     MAX COMBO: x%d"),
		GM->GetCurrentWave(), GM->GetTotalKills(), GM->GetScore(), GM->GetLiveWPM(), GM->GetPeakWPM(), GM->GetAccuracyPercent(), GM->GetMaxComboCount());
	FCanvasTextItem SumIt(FVector2D(BX + 28.f, BY + 68.f), FText::FromString(Summary), Font, FLinearColor::White);
	SumIt.Scale = FVector2D(1.05f, 1.05f);
	Canvas->DrawItem(SumIt);

	// 26-Key QWERTY Error Rate Heatmap!
	FCanvasTextItem MapLbl(FVector2D(BX + 28.f, BY + 148.f), FText::FromString(TEXT("26-KEY AVIONICS ACCURACY HEATMAP (GREEN = CLEAN  |  RED = HIGH ERROR):")), Font, FLinearColor(0.7f, 0.85f, 0.95f));
	MapLbl.Scale = FVector2D(0.92f, 0.92f);
	Canvas->DrawItem(MapLbl);

	static const TCHAR* Rows[3] = { TEXT("QWERTYUIOP"), TEXT("ASDFGHJKL"), TEXT("ZXCVBNM") };
	const TMap<TCHAR, FTypeceptorKeyStat>& Stats = GM->GetKeyStats();
	for (int32 r = 0; r < 3; ++r)
	{
		const FString RowStr(Rows[r]);
		const float RowStart = BX + 78.f + r * 26.f;
		const float RowY = BY + 184.f + r * 54.f;
		for (int32 c = 0; c < RowStr.Len(); ++c)
		{
			const TCHAR KeyCh = RowStr[c];
			const FTypeceptorKeyStat Stat = Stats.FindRef(KeyCh);
			const int32 Total = Stat.TotalHits + Stat.TotalErrors;
			FLinearColor KeyCol(0.22f, 0.30f, 0.38f, 0.7f);
			if (Total > 0)
			{
				const float ErrRatio = FMath::Clamp(static_cast<float>(Stat.TotalErrors) / static_cast<float>(Total), 0.0f, 1.0f);
				KeyCol = FMath::Lerp(FLinearColor(0.15f, 0.92f, 0.55f, 0.95f), FLinearColor(1.0f, 0.18f, 0.18f, 0.98f), FMath::Sqrt(ErrRatio));
			}
			const float KX = RowStart + c * 58.f;
			DrawBoxWithBorder(KX, RowY, 50.f, 46.f, FLinearColor(0.05f, 0.08f, 0.13f, 0.95f), KeyCol, 2.0f);
			DrawHighlightedWord(FString::Chr(KeyCh), 0, KX + 25.f, RowY + 23.f, 1.15f, KeyCol, false);
		}
	}

	const FString& Buf = GM->GetInputBuffer();
	const int32 RetryMatch = (!Buf.IsEmpty() && FString(TEXT("RETRY")).StartsWith(Buf, ESearchCase::IgnoreCase)) ? Buf.Len() : 0;
	DrawBoxWithBorder(W * 0.5f - 180.f, BY + BoxH - 62.f, 360.f, 44.f, FLinearColor(0.06f, 0.12f, 0.18f, 0.95f), FLinearColor(0.20f, 0.95f, 0.65f), 2.0f);
	DrawHighlightedWord(TEXT("RETRY"), RetryMatch, W * 0.5f, BY + BoxH - 40.f, 1.45f, FLinearColor(0.25f, 1.0f, 0.68f), false);
}

void ATypeceptorHUD::DrawBoxWithBorder(float X, float Y, float Width, float Height, const FLinearColor& FillCol, const FLinearColor& BorderCol, float BorderThickness)
{
	DrawRect(FillCol, X, Y, Width, Height);
	DrawRect(BorderCol, X, Y, Width, BorderThickness);
	DrawRect(BorderCol, X, Y + Height - BorderThickness, Width, BorderThickness);
	DrawRect(BorderCol, X, Y, BorderThickness, Height);
	DrawRect(BorderCol, X + Width - BorderThickness, Y, BorderThickness, Height);
}

void ATypeceptorHUD::DrawHighlightedWord(const FString& FullWord, int32 MatchedLen, float CenterX, float CenterY, float Scale, const FLinearColor& UnmatchedCol, bool bJammed)
{
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (!Font || FullWord.IsEmpty()) return;

	FString DisplayWord = FullWord;
	if (bJammed && DisplayWord.Len() >= 4)
	{
		const int32 GlitchIdx = 1 + (static_cast<int32>(GetWorld()->GetTimeSeconds() * 6.0f) % (DisplayWord.Len() - 2));
		if ((static_cast<int32>(GetWorld()->GetTimeSeconds() * 9.0f) % 2) == 0)
		{
			DisplayWord[GlitchIdx] = TEXT('_');
		}
	}

	const FVector2D TotalSz = MeasureTextSize(DisplayWord, Scale);
	const float StartX = CenterX - TotalSz.X * 0.5f;
	const float StartY = CenterY - TotalSz.Y * 0.5f;

	// Subtle dark tactical pill background behind every 3D word for 100% readability against bright white clouds!
	DrawRect(FLinearColor(0.01f, 0.03f, 0.07f, 0.68f), StartX - 8.f, StartY - 3.f, TotalSz.X + 16.f, TotalSz.Y + 6.f);

	MatchedLen = FMath::Clamp(MatchedLen, 0, DisplayWord.Len());
	if (MatchedLen > 0)
	{
		const FString Prefix = DisplayWord.Left(MatchedLen);
		const FString Rest = DisplayWord.Mid(MatchedLen);
		const FVector2D PrefixSz = MeasureTextSize(Prefix, Scale);

		FCanvasTextItem PreItem(FVector2D(StartX, StartY), FText::FromString(Prefix), Font, FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));
		PreItem.Scale = FVector2D(Scale, Scale);
		PreItem.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(PreItem);

		// Bright cyan underline bar beneath matched prefix!
		DrawRect(FLinearColor(0.10f, 0.95f, 1.0f, 1.0f), StartX, StartY + TotalSz.Y + 1.f, PrefixSz.X, 2.5f);

		if (!Rest.IsEmpty())
		{
			FCanvasTextItem RestItem(FVector2D(StartX + PrefixSz.X, StartY), FText::FromString(Rest), Font, UnmatchedCol);
			RestItem.Scale = FVector2D(Scale, Scale);
			RestItem.EnableShadow(FLinearColor::Black);
			Canvas->DrawItem(RestItem);
		}
	}
	else
	{
		FCanvasTextItem FullItem(FVector2D(StartX, StartY), FText::FromString(DisplayWord), Font, bJammed ? FLinearColor(0.88f, 0.42f, 1.0f, 0.95f) : UnmatchedCol);
		FullItem.Scale = FVector2D(Scale, Scale);
		FullItem.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(FullItem);
	}
}

FVector2D ATypeceptorHUD::MeasureTextSize(const FString& Text, float Scale) const
{
	UFont* Font = GEngine ? GEngine->GetLargeFont() : nullptr;
	if (!Font) return FVector2D(Text.Len() * 12.f * Scale, 20.f * Scale);
	float XL = 0.f, YL = 0.f;
	Canvas->TextSize(Font, Text, XL, YL, Scale, Scale);
	return FVector2D(XL, YL);
}
