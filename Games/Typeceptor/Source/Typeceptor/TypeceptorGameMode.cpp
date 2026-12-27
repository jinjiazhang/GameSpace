#include "TypeceptorGameMode.h"
#include "TypeceptorJetPawn.h"
#include "TypeceptorPlayerController.h"
#include "TypeceptorHUD.h"
#include "TypeceptorEnemy.h"
#include "TypeceptorMissile.h"
#include "TypeceptorWordLibrary.h"
#include "TypeceptorSpeech.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"

ATypeceptorGameMode::ATypeceptorGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ATypeceptorJetPawn::StaticClass();
	PlayerControllerClass = ATypeceptorPlayerController::StaticClass();
	HUDClass = ATypeceptorHUD::StaticClass();
}

void ATypeceptorGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Reload editable Content/WordLists/WordList_Grade3.csv every time PIE/Game starts!
	FTypeceptorWordLibrary::ReloadExternalWordList();
	FTypeceptorSpeechEngine::Initialize();

	for (TCHAR C = TEXT('A'); C <= TEXT('Z'); ++C)
	{
		KeyStats.FindOrAdd(C);
	}

	EnsureSkyEnvironment();

	PlayerJet = Cast<ATypeceptorJetPawn>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!PlayerJet.IsValid() && GetWorld())
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATypeceptorJetPawn* NewJet = GetWorld()->SpawnActor<ATypeceptorJetPawn>(ATypeceptorJetPawn::StaticClass(), FVector(0.f, 0.f, 180000.f), FRotator::ZeroRotator, SpawnParams);
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->Possess(NewJet);
		}
		PlayerJet = NewJet;
	}
	else if (PlayerJet.IsValid() && PlayerJet->GetActorLocation().Z < 50000.0f)
	{
		PlayerJet->SetActorLocation(FVector(0.0f, 0.0f, 180000.0f));
	}

	LastKeyTimestamp = FPlatformTime::Seconds();
	StartNextWave();
}

void ATypeceptorGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FTypeceptorSpeechEngine::Shutdown();
	Super::EndPlay(EndPlayReason);
}

void ATypeceptorGameMode::EnsureSkyEnvironment()
{
	UWorld* World = GetWorld();
	if (!World) return;

	bool bHasSkyAtmo = false;
	bool bHasCloud = false;
	bool bHasSkyLight = false;
	bool bHasFog = false;

	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It) { bHasSkyAtmo = true; break; }
	for (TActorIterator<AVolumetricCloud> It(World); It; ++It) { bHasCloud = true; break; }
	for (TActorIterator<ADirectionalLight> It(World); It; ++It) { SunLightActor = *It; break; }
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		bHasSkyLight = true;
		if (It->GetLightComponent())
		{
			It->GetLightComponent()->SetIntensity(2.8f);
			It->GetLightComponent()->RecaptureSky();
		}
		break;
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { bHasFog = true; break; }

	if (!bHasSkyAtmo)
	{
		World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (!bHasCloud)
	{
		World->SpawnActor<AVolumetricCloud>(AVolumetricCloud::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (SunLightActor.IsValid())
	{
		SunLightActor->SetActorRotation(FRotator(-38.0f, -42.0f, 0.0f));
		if (UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(SunLightActor->GetLightComponent()))
		{
			DLC->SetMobility(EComponentMobility::Movable);
			DLC->SetAtmosphereSunLight(true);
			DLC->SetIntensity(13.5f);
		}
	}
	else
	{
		ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector::ZeroVector, FRotator(-38.0f, -42.0f, 0.0f));
		if (Sun && Sun->GetLightComponent())
		{
			if (UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				DLC->SetMobility(EComponentMobility::Movable);
				DLC->SetAtmosphereSunLight(true);
				DLC->SetIntensity(13.5f);
				DLC->SetLightColor(FLinearColor(1.0f, 0.96f, 0.90f));
			}
		}
		SunLightActor = Sun;
	}
	if (!bHasSkyLight)
	{
		ASkyLight* Sky = World->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
		if (Sky && Sky->GetLightComponent())
		{
			Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
			Sky->GetLightComponent()->bRealTimeCapture = true;
			Sky->GetLightComponent()->SetIntensity(2.6f);
			Sky->GetLightComponent()->RecaptureSky();
		}
	}
	if (!bHasFog)
	{
		AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
		if (Fog && Fog->GetComponent())
		{
			Fog->GetComponent()->SetFogDensity(0.003f);
			Fog->GetComponent()->SetVolumetricFog(false);
		}
	}
}

void ATypeceptorGameMode::UpdateDynamicSkyLighting(float DeltaSeconds)
{
	if (!SunLightActor.IsValid()) return;
	const float CyclePhase = FMath::Fmod(static_cast<float>(FMath::Max(0, CurrentWave - 1)), 8.0f);
	float TargetPitch = -38.0f;
	if (CyclePhase < 3.0f) TargetPitch = -40.0f + CyclePhase * 4.5f;
	else if (CyclePhase < 5.0f) TargetPitch = -22.0f + (CyclePhase - 3.0f) * 4.0f;
	else if (CyclePhase < 7.0f) TargetPitch = -13.0f;
	else TargetPitch = -34.0f;

	const FRotator CurRot = SunLightActor->GetActorRotation();
	SunLightActor->SetActorRotation(FRotator(FMath::FInterpTo(CurRot.Pitch, TargetPitch, DeltaSeconds, 0.45f), CurRot.Yaw + DeltaSeconds * 0.4f, 0.0f));
}

void ATypeceptorGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (StatusBannerTimer > 0.0f)
	{
		StatusBannerTimer = FMath::Max(0.0f, StatusBannerTimer - DeltaSeconds);
	}

	UpdateDynamicSkyLighting(DeltaSeconds);
	ActiveEnemies.RemoveAll([](const TObjectPtr<ATypeceptorEnemy>& E) { return !IsValid(E); });

	if (GamePhase == ETypeceptorGamePhase::Combat)
	{
		CombatElapsedSeconds += DeltaSeconds;
		if (CombatElapsedSeconds > 2.0f)
		{
			const float RawWPM = (static_cast<float>(TotalCorrectChars) / 5.0f) / (CombatElapsedSeconds / 60.0f);
			LiveWPM = FMath::FInterpTo(LiveWPM, RawWPM, DeltaSeconds, 2.5f);
			PeakWPM = FMath::Max(PeakWPM, LiveWPM);
		}

		if (FocusRemainingSeconds > 0.0f)
		{
			FocusRemainingSeconds = FMath::Max(0.0f, FocusRemainingSeconds - DeltaSeconds);
		}

		if (PlayerJet.IsValid())
		{
			PlayerJet->UpdateFlightIntensity(ComboCount, LiveWPM, FocusRemainingSeconds > 0.0f);
		}

		// Wingman auto-support upgrade (FCSPreReader): fires a free support missile every 12s!
		const int32 WingmanRank = GetUpgradeRank(ETypeceptorUpgradeId::FCSPreReader);
		if (WingmanRank > 0 && ActiveEnemies.Num() > 0)
		{
			WingmanAssistTimer += DeltaSeconds;
			const float Interval = FMath::Max(6.0f, 13.0f - WingmanRank * 2.0f);
			if (WingmanAssistTimer >= Interval)
			{
				WingmanAssistTimer = 0.0f;
				for (ATypeceptorEnemy* E : ActiveEnemies)
				{
					if (IsValid(E) && !E->bMissileInbound && !E->bCoreProtectedByParts)
					{
						FTypeceptorSpeechEngine::SpeakEnglishWord(this, E->AssignedWord);
						FireMissileAtEnemy(E, true);
						ShowBanner(FString::Printf(TEXT("僚机支援命中：%s (%s)"), *E->AssignedWord, *E->ChineseMeaning), FLinearColor(0.35f, 0.92f, 1.0f), 1.6f);
						break;
					}
				}
			}
		}

		if (PendingSalvoTargets.Num() > 0)
		{
			SalvoTickAccum += DeltaSeconds;
			while (SalvoTickAccum >= 0.08f && PendingSalvoTargets.Num() > 0)
			{
				SalvoTickAccum -= 0.08f;
				TWeakObjectPtr<ATypeceptorEnemy> NextTgt = PendingSalvoTargets[0];
				PendingSalvoTargets.RemoveAt(0);
				if (NextTgt.IsValid())
				{
					FireMissileAtEnemy(NextTgt.Get(), true);
				}
			}
		}

		if (ActiveEnemies.Num() == 0 && PendingSalvoTargets.Num() == 0)
		{
			if (PendingWaveDelay < 0.0f)
			{
				PendingWaveDelay = 1.25f;
			}
			else
			{
				PendingWaveDelay -= DeltaSeconds;
				if (PendingWaveDelay <= 0.0f)
				{
					PendingWaveDelay = -1.0f;
					EnterUpgradePhase();
				}
			}
		}
	}
}

void ATypeceptorGameMode::OnAlphaKeyPressed(TCHAR InputLetter)
{
	const TCHAR UpperStatKey = FChar::ToUpper(InputLetter);
	const TCHAR LowerChar = FChar::ToLower(InputLetter);
	if (UpperStatKey < TEXT('A') || UpperStatKey > TEXT('Z'))
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	const float ReactionDt = FMath::Clamp(static_cast<float>(Now - LastKeyTimestamp), 0.02f, 2.5f);
	LastKeyTimestamp = Now;

	const FString CandidateBuffer = InputBuffer + FString::Chr(LowerChar);
	TotalTypedChars++;

	bool bMatchesAnyPrefix = false;
	bool bExactTargetLock = false;
	FString WordToPronounce;

	if (GamePhase == ETypeceptorGamePhase::Combat)
	{
		for (const ATypeceptorEnemy* Enemy : ActiveEnemies)
		{
			if (IsValid(Enemy) && !Enemy->bMissileInbound && !Enemy->bCoreProtectedByParts)
			{
				if (Enemy->AssignedWord.StartsWith(CandidateBuffer, ESearchCase::IgnoreCase))
				{
					bMatchesAnyPrefix = true;
					if (Enemy->AssignedWord.Equals(CandidateBuffer, ESearchCase::IgnoreCase))
					{
						bExactTargetLock = true;
						WordToPronounce = Enemy->AssignedWord;
					}
				}
			}
		}
		static const TPair<FString, ETypeceptorSkillId> SkillWords[] = {
			{ TEXT("flare"),  ETypeceptorSkillId::Flare },
			{ TEXT("focus"),  ETypeceptorSkillId::Focus },
			{ TEXT("repair"), ETypeceptorSkillId::Repair },
			{ TEXT("salvo"),  ETypeceptorSkillId::Salvo }
		};
		for (const auto& Pair : SkillWords)
		{
			if (CanActivateSkill(Pair.Value) && Pair.Key.StartsWith(CandidateBuffer, ESearchCase::IgnoreCase))
			{
				bMatchesAnyPrefix = true;
				if (Pair.Key.Equals(CandidateBuffer, ESearchCase::IgnoreCase))
				{
					bExactTargetLock = true;
					WordToPronounce = Pair.Key;
				}
			}
		}
	}
	else if (GamePhase == ETypeceptorGamePhase::Upgrading)
	{
		static const FString ShortChoices[3] = { TEXT("a"), TEXT("b"), TEXT("c") };
		for (int32 i = 0; i < OfferedUpgrades.Num() && i < 3; ++i)
		{
			if (ShortChoices[i].Equals(CandidateBuffer, ESearchCase::IgnoreCase))
			{
				bMatchesAnyPrefix = true;
				bExactTargetLock = true;
			}
		}
	}
	else if (GamePhase == ETypeceptorGamePhase::GameOver)
	{
		if (FString(TEXT("retry")).StartsWith(CandidateBuffer, ESearchCase::IgnoreCase))
		{
			bMatchesAnyPrefix = true;
			bExactTargetLock = FString(TEXT("retry")).Equals(CandidateBuffer, ESearchCase::IgnoreCase);
			if (bExactTargetLock) WordToPronounce = TEXT("retry");
		}
	}

	InputBuffer = CandidateBuffer;

	FTypeceptorKeyStat& Stat = KeyStats.FindOrAdd(UpperStatKey);
	Stat.TotalReactionSeconds += ReactionDt;

	if (bMatchesAnyPrefix)
	{
		Stat.TotalHits++;
		TotalCorrectChars++;
		ConsecutiveCleanKeystrokes++;

		const int32 CiwsRank = GetUpgradeRank(ETypeceptorUpgradeId::LaserCIWS);
		if (CiwsRank > 0 && GamePhase == ETypeceptorGamePhase::Combat)
		{
			const int32 Threshold = FMath::Max(6, 12 - CiwsRank * 2);
			if (ConsecutiveCleanKeystrokes % Threshold == 0)
			{
				for (ATypeceptorEnemy* E : ActiveEnemies)
				{
					if (IsValid(E) && !E->bMissileInbound && E->EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
					{
						ShowBanner(TEXT("激光近防炮自动击毁来袭导弹！"), FLinearColor(1.0f, 0.78f, 0.15f), 1.4f);
						FireMissileAtEnemy(E, true);
						break;
					}
				}
			}
		}

		if (bExactTargetLock && !bHadExactLockLastKey)
		{
			// SPEAK THE WORD ALOUD RIGHT BEFORE MISSILE LAUNCH!
			if (!WordToPronounce.IsEmpty())
			{
				FTypeceptorSpeechEngine::SpeakEnglishWord(this, WordToPronounce);
			}
			// Soft lock chime so voice pronunciation is loud and crystal clear
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_RadarLockTone.SFX_RadarLockTone"), 0.24f, 1.0f);
		}
		else
		{
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.42f, FMath::FRandRange(0.97f, 1.05f));
		}
	}
	else
	{
		Stat.TotalErrors++;
		ConsecutiveCleanKeystrokes = 0;
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.35f, 0.72f);
	}

	bHadExactLockLastKey = bExactTargetLock;
}

void ATypeceptorGameMode::OnBackspacePressed()
{
	if (InputBuffer.Len() > 0)
	{
		InputBuffer.LeftChopInline(1);
		bHadExactLockLastKey = (FindExactLockedEnemy() != nullptr);
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.38f, 0.85f);
	}
}

void ATypeceptorGameMode::OnClearBufferPressed()
{
	if (InputBuffer.Len() > 0)
	{
		InputBuffer.Empty();
		bHadExactLockLastKey = false;
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.40f, 0.78f);
	}
}

void ATypeceptorGameMode::PronounceEnemyWord(ATypeceptorEnemy* Enemy)
{
	if (!IsValid(Enemy) || Enemy->AssignedWord.IsEmpty()) return;
	FTypeceptorSpeechEngine::SpeakEnglishWord(this, Enemy->AssignedWord);
	if (Enemy->ChineseMeaning.IsEmpty())
	{
		ShowBanner(FString::Printf(TEXT("发音朗读：%s  （请在键盘拼写后按空格发射）"), *Enemy->AssignedWord), FLinearColor(0.30f, 0.96f, 1.0f), 2.2f);
	}
	else
	{
		ShowBanner(FString::Printf(TEXT("发音朗读：%s 【%s】 — 请在键盘拼写后按空格发射！"), *Enemy->AssignedWord, *Enemy->ChineseMeaning), FLinearColor(0.30f, 0.96f, 1.0f), 2.4f);
	}
}

void ATypeceptorGameMode::OnSpaceLaunchPressed()
{
	if (InputBuffer.IsEmpty())
	{
		return;
	}

	const FString LowerCmd = InputBuffer.ToLower();
	InputBuffer.Empty();
	bHadExactLockLastKey = false;

	if (GamePhase == ETypeceptorGamePhase::GameOver)
	{
		if (LowerCmd == TEXT("retry") || LowerCmd == TEXT("go"))
		{
			RestartSortie();
		}
		else
		{
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_LockFail.SFX_LockFail"), 0.55f, 1.0f);
		}
		return;
	}

	if (GamePhase == ETypeceptorGamePhase::Upgrading)
	{
		int32 PickedIdx = -1;
		if (LowerCmd == TEXT("a") || LowerCmd == TEXT("alpha")) PickedIdx = 0;
		else if (LowerCmd == TEXT("b") || LowerCmd == TEXT("bravo")) PickedIdx = 1;
		else if (LowerCmd == TEXT("c") || LowerCmd == TEXT("charlie")) PickedIdx = 2;

		if (OfferedUpgrades.IsValidIndex(PickedIdx))
		{
			ApplyChosenUpgrade(OfferedUpgrades[PickedIdx]);
		}
		else
		{
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_LockFail.SFX_LockFail"), 0.55f, 1.0f);
			ShowBanner(TEXT("请用鼠标点击升级卡，或按 a / b / c + 空格选择！"), FLinearColor(1.0f, 0.65f, 0.20f), 1.8f);
		}
		return;
	}

	if (TryExecuteTacticalSkill(LowerCmd))
	{
		return;
	}

	ATypeceptorEnemy* MatchedEnemy = nullptr;
	for (ATypeceptorEnemy* Enemy : ActiveEnemies)
	{
		if (IsValid(Enemy) && !Enemy->bMissileInbound && !Enemy->bCoreProtectedByParts && Enemy->AssignedWord.Equals(LowerCmd, ESearchCase::IgnoreCase))
		{
			MatchedEnemy = Enemy;
			break;
		}
	}

	if (MatchedEnemy)
	{
		// Ensure pronunciation plays if not already playing from 0.1s ago!
		FTypeceptorSpeechEngine::SpeakEnglishWord(this, MatchedEnemy->AssignedWord);

		const int32 WordLen = MatchedEnemy->AssignedWord.Len();
		const TCHAR FirstChar = (WordLen > 0) ? FChar::ToLower(MatchedEnemy->AssignedWord[0]) : 0;

		ComboCount++;
		MaxComboCount = FMath::Max(MaxComboCount, ComboCount);
		ConsecutiveCleanLaunches++;

		float EnergyGain = 6.0f + WordLen * 1.6f + FMath::Min(ComboCount * 0.3f, 8.0f);
		const int32 OverclockRank = GetUpgradeRank(ETypeceptorUpgradeId::AfterburnerOverclock);
		if (OverclockRank > 0)
		{
			EnergyGain *= (1.0f + 0.45f * OverclockRank);
		}
		TacticalEnergy = FMath::Clamp(TacticalEnergy + EnergyGain, 0.0f, 100.0f);
		Score += WordLen * 100 * (1 + ComboCount / 4);

		if (!MatchedEnemy->ChineseMeaning.IsEmpty())
		{
			ShowBanner(FString::Printf(TEXT("发射命中！ %s  =  %s"), *MatchedEnemy->AssignedWord, *MatchedEnemy->ChineseMeaning), FLinearColor(0.25f, 1.0f, 0.68f), 1.6f);
		}

		if (MatchedEnemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile && PlayerJet.IsValid())
		{
			PlayerJet->TriggerBarrelRoll((MatchedEnemy->GetActorLocation().Y >= 0.0f) ? -1.0f : 1.0f);
		}

		FireMissileAtEnemy(MatchedEnemy, false);

		if (GetUpgradeRank(ETypeceptorUpgradeId::InitialResonance) > 0 && FirstChar != 0 && FirstChar == LastLockedInitial)
		{
			TacticalEnergy = FMath::Clamp(TacticalEnergy + 20.0f, 0.0f, 100.0f);
			ShowBanner(FString::Printf(TEXT("首字母 '%c' 共鸣！能量 +20"), FirstChar), FLinearColor(1.0f, 0.72f, 0.15f), 1.5f);
		}
		LastLockedInitial = FirstChar;

		if (GetUpgradeRank(ETypeceptorUpgradeId::TwinPylonLink) > 0 && WordLen >= 5)
		{
			for (ATypeceptorEnemy* BonusTgt : ActiveEnemies)
			{
				if (IsValid(BonusTgt) && !BonusTgt->bMissileInbound && !BonusTgt->bCoreProtectedByParts && BonusTgt != MatchedEnemy)
				{
					FireMissileAtEnemy(BonusTgt, true);
					break;
				}
			}
		}

		if (GetUpgradeRank(ETypeceptorUpgradeId::HiveMicroPod) > 0 && (ConsecutiveCleanLaunches % 3 == 0))
		{
			for (ATypeceptorEnemy* HiveTgt : ActiveEnemies)
			{
				if (IsValid(HiveTgt) && !HiveTgt->bMissileInbound && !HiveTgt->bCoreProtectedByParts)
				{
					FireMissileAtEnemy(HiveTgt, true);
					break;
				}
			}
		}
	}
	else
	{
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_LockFail.SFX_LockFail"), 0.50f, 1.0f);
		ConsecutiveCleanLaunches = 0;
		if (RemainingComboGuards > 0)
		{
			RemainingComboGuards--;
			ShowBanner(TEXT("拼写未匹配已清空（连击保护罩生效！）"), FLinearColor(0.85f, 0.60f, 1.0f), 1.5f);
		}
		else
		{
			ComboCount = 0;
			ShowBanner(TEXT("拼写未完整匹配，输入框已自动清空，请重新输入！"), FLinearColor(1.0f, 0.45f, 0.25f), 1.6f);
		}
	}
}

void ATypeceptorGameMode::FireMissileAtEnemy(ATypeceptorEnemy* TargetEnemy, bool bFreeBonusMissile)
{
	if (!IsValid(TargetEnemy) || !GetWorld()) return;

	TargetEnemy->bMissileInbound = true;

	FTransform LaunchXform(FRotator::ZeroRotator, FVector(0.f, 0.f, 180000.f));
	float BaseCruise = 5200.0f;
	if (PlayerJet.IsValid())
	{
		LaunchXform = PlayerJet->ConsumeNextMissileLaunchTransform();
		BaseCruise = PlayerJet->CruiseSpeed;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATypeceptorMissile* Missile = GetWorld()->SpawnActor<ATypeceptorMissile>(
		ATypeceptorMissile::StaticClass(),
		LaunchXform.GetLocation(),
		LaunchXform.GetRotation().Rotator(),
		Params);

	if (Missile)
	{
		const float SpeedMul = 1.0f + 0.75f * GetUpgradeRank(ETypeceptorUpgradeId::SupersonicBooster);
		const bool bHasHE = GetUpgradeRank(ETypeceptorUpgradeId::HEFragWarhead) > 0;
		Missile->LaunchAtTarget(TargetEnemy, BaseCruise, SpeedMul, bHasHE);
	}

	// Moderate launch whoosh volume so the spoken English word remains clear!
	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_MissileLaunch.SFX_MissileLaunch"), bFreeBonusMissile ? 0.32f : 0.42f, bFreeBonusMissile ? 1.15f : 1.0f);
}

bool ATypeceptorGameMode::TriggerSkillById(ETypeceptorSkillId Skill)
{
	switch (Skill)
	{
	case ETypeceptorSkillId::Flare:  return TryExecuteTacticalSkill(TEXT("flare"));
	case ETypeceptorSkillId::Focus:  return TryExecuteTacticalSkill(TEXT("focus"));
	case ETypeceptorSkillId::Repair: return TryExecuteTacticalSkill(TEXT("repair"));
	case ETypeceptorSkillId::Salvo:  return TryExecuteTacticalSkill(TEXT("salvo"));
	}
	return false;
}

void ATypeceptorGameMode::SelectUpgradeByIndex(int32 CardIndex)
{
	if (GamePhase == ETypeceptorGamePhase::Upgrading && OfferedUpgrades.IsValidIndex(CardIndex))
	{
		InputBuffer.Empty();
		bHadExactLockLastKey = false;
		ApplyChosenUpgrade(OfferedUpgrades[CardIndex]);
	}
}

void ATypeceptorGameMode::TriggerRetrySortie()
{
	if (GamePhase == ETypeceptorGamePhase::GameOver)
	{
		InputBuffer.Empty();
		RestartSortie();
	}
}

bool ATypeceptorGameMode::TryExecuteTacticalSkill(const FString& LowerCmd)
{
	if (LowerCmd == TEXT("flare") && CanActivateSkill(ETypeceptorSkillId::Flare))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Flare);
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_FlareSalvo.SFX_FlareSalvo"), 0.70f, 1.0f);

		if (PlayerJet.IsValid() && GetWorld())
		{
			PlayerJet->TriggerBarrelRoll(1.0f);
			const FVector JetLoc = PlayerJet->GetActorLocation();
			for (int32 i = 0; i < 14; ++i)
			{
				const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
				const FVector EjectVel = FVector(PlayerJet->CruiseSpeed * 0.45f, Side * FMath::FRandRange(800.f, 2200.f), FMath::FRandRange(-400.f, 950.f));
				if (ATypeceptorFlareFX* Flare = GetWorld()->SpawnActor<ATypeceptorFlareFX>(ATypeceptorFlareFX::StaticClass(), JetLoc + FVector(-500.f, Side * 180.f, 0.f), FRotator::ZeroRotator))
				{
					Flare->InitializeFlare(EjectVel);
				}
			}
		}

		int32 ClearedMissiles = 0;
		TArray<ATypeceptorEnemy*> ToDestroy;
		for (ATypeceptorEnemy* E : ActiveEnemies)
		{
			if (IsValid(E) && E->EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
			{
				ToDestroy.Add(E);
			}
		}
		for (ATypeceptorEnemy* M : ToDestroy)
		{
			ClearedMissiles++;
			if (GetWorld())
			{
				if (ATypeceptorExplosionFX* Boom = GetWorld()->SpawnActor<ATypeceptorExplosionFX>(ATypeceptorExplosionFX::StaticClass(), M->GetActorLocation(), FRotator::ZeroRotator))
				{
					Boom->InitializeExplosion(0.85f, FLinearColor(1.0f, 0.78f, 0.18f));
				}
			}
			M->Destroy();
		}

		const int32 SiphonRank = GetUpgradeRank(ETypeceptorUpgradeId::FlareSiphon);
		if (SiphonRank > 0 && ClearedMissiles > 0)
		{
			PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + ClearedMissiles * 12.0f * SiphonRank);
		}
		ShowBanner(FString::Printf(TEXT("热诱弹释放！已清空 %d 枚来袭导弹"), ClearedMissiles), FLinearColor(1.0f, 0.80f, 0.15f), 2.0f);
		return true;
	}

	if (LowerCmd == TEXT("focus") && CanActivateSkill(ETypeceptorSkillId::Focus))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Focus);
		FocusRemainingSeconds = 7.5f;
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 0.75f, 1.15f);
		ShowBanner(TEXT("子弹时间开启：全场敌机慢动作 7.5 秒！"), FLinearColor(0.10f, 1.0f, 0.72f), 2.2f);
		return true;
	}

	if (LowerCmd == TEXT("repair") && CanActivateSkill(ETypeceptorSkillId::Repair))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Repair);
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 45.0f);
		if (PlayerJet.IsValid())
		{
			PlayerJet->TriggerShieldFlash(FLinearColor(0.15f, 1.0f, 0.45f));
		}
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 0.75f, 0.95f);
		ShowBanner(TEXT("纳米护盾修复完成（+45 护盾）！"), FLinearColor(0.20f, 1.0f, 0.45f), 1.8f);
		return true;
	}

	if (LowerCmd == TEXT("salvo") && CanActivateSkill(ETypeceptorSkillId::Salvo))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Salvo);
		const int32 MaxTargets = 6 + GetUpgradeRank(ETypeceptorUpgradeId::SalvoExpansion) * 4;
		int32 Queued = 0;
		for (ATypeceptorEnemy* E : ActiveEnemies)
		{
			if (Queued >= MaxTargets) break;
			if (IsValid(E) && !E->bMissileInbound && !E->bCoreProtectedByParts)
			{
				E->bMissileInbound = true;
				PendingSalvoTargets.Add(E);
				Queued++;
			}
		}
		ShowBanner(FString::Printf(TEXT("全弹齐射！已锁定 %d 个目标！"), Queued), FLinearColor(0.10f, 0.92f, 1.0f), 2.2f);
		return true;
	}

	return false;
}

int32 ATypeceptorGameMode::GetSkillEnergyCost(ETypeceptorSkillId Skill) const
{
	switch (Skill)
	{
	case ETypeceptorSkillId::Flare:  return 30;
	case ETypeceptorSkillId::Focus:  return 45;
	case ETypeceptorSkillId::Repair: return 50;
	case ETypeceptorSkillId::Salvo:  return FMath::Max(45, 75 - GetUpgradeRank(ETypeceptorUpgradeId::SalvoExpansion) * 15);
	}
	return 50;
}

bool ATypeceptorGameMode::CanActivateSkill(ETypeceptorSkillId Skill) const
{
	return GamePhase == ETypeceptorGamePhase::Combat && TacticalEnergy >= static_cast<float>(GetSkillEnergyCost(Skill));
}

void ATypeceptorGameMode::StartNextWave()
{
	CurrentWave++;
	GamePhase = ETypeceptorGamePhase::Combat;
	InputBuffer.Empty();
	bHadExactLockLastKey = false;
	RemainingComboGuards = GetUpgradeRank(ETypeceptorUpgradeId::FaultStabilizer) * 2;

	const int32 AegisRank = GetUpgradeRank(ETypeceptorUpgradeId::ReactiveAegis);
	if (AegisRank > 0)
	{
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 30.0f * AegisRank);
	}

	// Boss Wave every 5th wave (kid-friendly 3 hardpoints on first Boss at Wave 5, 5 hardpoints at Wave 10+)
	if (CurrentWave % 5 == 0)
	{
		ATypeceptorEnemy* Boss = SpawnEnemyUnit(ETypeceptorEnemyKind::ArsenalBoss, FVector(6400.0f, 0.0f, 680.0f));
		if (Boss)
		{
			TArray<FName> BossSockets = {
				TEXT("SOCKET_Part_RadarTower"),
				TEXT("SOCKET_Part_MissileBay_L"),
				TEXT("SOCKET_Part_MissileBay_R")
			};
			if (CurrentWave >= 10)
			{
				BossSockets.Add(TEXT("SOCKET_Part_Engine_L1"));
				BossSockets.Add(TEXT("SOCKET_Part_Engine_R1"));
			}
			for (const FName& Sock : BossSockets)
			{
				SpawnEnemyUnit(ETypeceptorEnemyKind::BossSubPart, FVector::ZeroVector, Boss, Sock);
			}
		}
		ShowBanner(FString::Printf(TEXT("第 %d 关：巨型空中母舰 Boss 登场！先击破子部件！"), CurrentWave), FLinearColor(1.0f, 0.35f, 0.18f), 3.2f);
		return;
	}

	// GENTLE ELEMENTARY SCHOOL GRADUAL DIFFICULTY PROGRESSION!
	// Wave 1: Only 2 calm planes (3-4 letter easy words, zero incoming missiles!)
	// Wave 2: Only 3 calm planes (3-4 letter easy words, zero incoming missiles!)
	// Wave 3: 2 calm planes + 1 very slow drone (introduces 4-5 letter Grade-3 words, zero missiles!)
	// Wave 4: 2 planes + 1 slow drone (gentle first slow incoming missile every ~18s)
	// Wave 6+: Gradually expands up to 4-5 targets, Heavy Gunship at Wave 6+, EW Spelling-Quiz Jammer at Wave 8+!
	int32 NumInterceptors = 2;
	int32 NumDrones = 0;
	int32 NumHeavy = 0;
	int32 NumJammers = 0;

	if (CurrentWave == 1)
	{
		NumInterceptors = 2;
	}
	else if (CurrentWave == 2)
	{
		NumInterceptors = 3;
	}
	else if (CurrentWave <= 4)
	{
		NumInterceptors = 2;
		NumDrones = 1;
	}
	else if (CurrentWave <= 7)
	{
		NumInterceptors = 2;
		NumDrones = 2;
		NumHeavy = (CurrentWave >= 6) ? 1 : 0;
	}
	else
	{
		NumInterceptors = FMath::Min(3, 2 + (CurrentWave - 6) / 3);
		NumDrones = FMath::Min(3, 1 + (CurrentWave - 5) / 2);
		NumHeavy = 1;
		NumJammers = (CurrentWave % 2 == 0) ? 1 : 0;
	}

	for (int32 i = 0; i < NumInterceptors; ++i)
	{
		const float SpreadY = (i - (NumInterceptors - 1) * 0.5f) * 1850.0f;
		const float SpreadZ = 320.0f + (i % 2) * 360.0f;
		const float DistX = 4400.0f + (i % 3) * 480.0f;
		SpawnEnemyUnit(ETypeceptorEnemyKind::LightInterceptor, FVector(DistX, SpreadY, SpreadZ));
	}

	for (int32 i = 0; i < NumDrones; ++i)
	{
		const float Lane = (i - (NumDrones - 1) * 0.5f);
		const float SpreadY = Lane * 1450.0f + ((NumDrones == 1) ? 0.0f : FMath::FRandRange(-100.f, 100.f));
		const float SpreadZ = 680.0f + (i % 2) * 280.0f;
		const float DistX = 5200.0f + i * 500.0f;
		SpawnEnemyUnit(ETypeceptorEnemyKind::SwarmDrone, FVector(DistX, SpreadY, SpreadZ));
	}

	for (int32 i = 0; i < NumHeavy; ++i)
	{
		const float SideY = (i % 2 == 0 ? -1.0f : 1.0f) * 1750.0f;
		SpawnEnemyUnit(ETypeceptorEnemyKind::HeavyGunship, FVector(5000.0f, SideY, 620.0f));
	}

	for (int32 i = 0; i < NumJammers; ++i)
	{
		SpawnEnemyUnit(ETypeceptorEnemyKind::EWJammer, FVector(5400.0f, 0.0f, 980.0f));
	}

	if (CurrentWave == 1)
	{
		ShowBanner(TEXT("第 1 关（热身练习）：看清飞机上的小写单词，拼完听发音，按空格发射！"), FLinearColor(0.25f, 1.0f, 0.72f), 3.5f);
	}
	else
	{
		ShowBanner(FString::Printf(TEXT("第 %d 关开始！加油拼写单词！"), CurrentWave), FLinearColor(0.25f, 0.95f, 1.0f), 2.2f);
	}
}

ATypeceptorEnemy* ATypeceptorGameMode::SpawnEnemyUnit(
	ETypeceptorEnemyKind Kind,
	const FVector& FormationOffset,
	ATypeceptorEnemy* ParentBoss,
	FName AttachSocket)
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;

	const FVector BasePos = PlayerJet.IsValid() ? PlayerJet->GetActorLocation() : FVector(0.f, 0.f, 180000.f);
	const FVector SpawnLoc = BasePos + FormationOffset;

	const FTypeceptorWordEntry WordEntry = FTypeceptorWordLibrary::PickUniqueWordEntry(Kind, CurrentWave, GatherActiveLowerWords());

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATypeceptorEnemy* NewEnemy = World->SpawnActor<ATypeceptorEnemy>(ATypeceptorEnemy::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params);
	if (NewEnemy)
	{
		NewEnemy->InitializeEnemy(this, Kind, WordEntry, FormationOffset, CurrentWave, ParentBoss, AttachSocket);
		ActiveEnemies.Add(NewEnemy);
	}
	return NewEnemy;
}

void ATypeceptorGameMode::SpawnEnemyIncomingMissile(const FVector& SpawnWorldPos)
{
	if (GamePhase != ETypeceptorGamePhase::Combat || !PlayerJet.IsValid() || CurrentWave < 4) return;

	// Cap simultaneous incoming missiles gently (1 in Waves 4-6, max 2-3 in higher waves!)
	int32 ActiveMissiles = 0;
	for (const ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E) && E->EnemyKind == ETypeceptorEnemyKind::IncomingMissile) ActiveMissiles++;
	}
	const int32 MaxAllowed = (CurrentWave <= 6) ? 1 : FMath::Min(3, 1 + (CurrentWave - 4) / 3);
	if (ActiveMissiles >= MaxAllowed) return;

	const FVector RelOffset = SpawnWorldPos - PlayerJet->GetActorLocation();
	SpawnEnemyUnit(ETypeceptorEnemyKind::IncomingMissile, RelOffset);
	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_MissileAlertBeep.SFX_MissileAlertBeep"), 0.45f, 1.0f);
}

void ATypeceptorGameMode::HandleEnemyReachedPlayer(ATypeceptorEnemy* Enemy, float BaseDamage)
{
	if (!IsValid(Enemy) || GamePhase != ETypeceptorGamePhase::Combat) return;

	PlayerHull = FMath::Max(0.0f, PlayerHull - BaseDamage);
	ComboCount = 0;
	if (PlayerJet.IsValid())
	{
		PlayerJet->TriggerDamageImpact();
	}

	if (GetWorld())
	{
		if (ATypeceptorExplosionFX* Boom = GetWorld()->SpawnActor<ATypeceptorExplosionFX>(ATypeceptorExplosionFX::StaticClass(), Enemy->GetActorLocation(), FRotator::ZeroRotator))
		{
			Boom->InitializeExplosion(0.90f, FLinearColor(1.0f, 0.25f, 0.10f));
		}
	}

	ActiveEnemies.Remove(Enemy);
	Enemy->Destroy();

	if (PlayerHull <= 0.0f)
	{
		GamePhase = ETypeceptorGamePhase::GameOver;
		InputBuffer.Empty();
		ShowBanner(TEXT("护盾耗尽！点击【再来一局】或输入 retry + 空格重新出发"), FLinearColor(1.0f, 0.35f, 0.20f), 5.0f);
	}
	else
	{
		ShowBanner(FString::Printf(TEXT("受到撞击！剩余护盾 %.0f"), PlayerHull), FLinearColor(1.0f, 0.35f, 0.20f), 1.6f);
	}
}

void ATypeceptorGameMode::NotifyEnemyDestroyed(ATypeceptorEnemy* Enemy, const FVector& ImpactPos)
{
	TotalKills++;
	Score += (Enemy && Enemy->EnemyKind == ETypeceptorEnemyKind::ArsenalBoss) ? 3000 : 200;
	ActiveEnemies.Remove(Enemy);
}

void ATypeceptorGameMode::AssignNextStageWord(ATypeceptorEnemy* Enemy)
{
	if (!IsValid(Enemy)) return;
	const FTypeceptorWordEntry NextEntry = FTypeceptorWordLibrary::PickUniqueWordEntry(Enemy->EnemyKind, CurrentWave, GatherActiveLowerWords());
	Enemy->AssignedWord = NextEntry.Word;
	Enemy->ChineseMeaning = NextEntry.ChineseMeaning;
	ShowBanner(TEXT("敌机护盾已击破！继续输入新单词彻底摧毁它！"), FLinearColor(1.0f, 0.76f, 0.15f), 1.8f);
}

void ATypeceptorGameMode::EnterUpgradePhase()
{
	GamePhase = ETypeceptorGamePhase::Upgrading;
	InputBuffer.Empty();
	bHadExactLockLastKey = false;
	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 0.75f, 1.0f);

	const TArray<FTypeceptorUpgradeDef>& All = FTypeceptorWordLibrary::GetAllUpgrades();
	TArray<int32> Indices;
	for (int32 i = 0; i < All.Num(); ++i) Indices.Add(i);
	for (int32 i = Indices.Num() - 1; i > 0; --i)
	{
		Indices.Swap(i, FMath::RandRange(0, i));
	}

	OfferedUpgrades.Reset();
	for (int32 i = 0; i < FMath::Min(3, Indices.Num()); ++i)
	{
		OfferedUpgrades.Add(All[Indices[i]]);
	}
}

void ATypeceptorGameMode::ApplyChosenUpgrade(const FTypeceptorUpgradeDef& Chosen)
{
	int32& Rank = InstalledUpgrades.FindOrAdd(Chosen.Id);
	Rank++;

	if (Chosen.Id == ETypeceptorUpgradeId::ReactiveAegis)
	{
		MaxPlayerHull += 30.0f;
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 30.0f);
	}

	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 0.85f, 1.15f);
	ShowBanner(FString::Printf(TEXT("已装备升级：%s（等级 %d）"), *Chosen.Title, Rank), Chosen.ThemeColor, 2.0f);
	StartNextWave();
}

void ATypeceptorGameMode::RestartSortie()
{
	FTypeceptorWordLibrary::ReloadExternalWordList();

	for (ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E)) E->Destroy();
	}
	ActiveEnemies.Empty();
	PendingSalvoTargets.Empty();
	InstalledUpgrades.Empty();

	CurrentWave = 0;
	MaxPlayerHull = 120.0f;
	PlayerHull = 120.0f;
	TacticalEnergy = 40.0f;
	ComboCount = 0;
	MaxComboCount = 0;
	TotalKills = 0;
	Score = 0;
	CombatElapsedSeconds = 0.0f;
	WingmanAssistTimer = 0.0f;
	TotalCorrectChars = 0;
	TotalTypedChars = 0;
	LiveWPM = 0.0f;
	PeakWPM = 0.0f;
	FocusRemainingSeconds = 0.0f;
	for (auto& Pair : KeyStats)
	{
		Pair.Value = FTypeceptorKeyStat();
	}

	StartNextWave();
}

TSet<FString> ATypeceptorGameMode::GatherActiveLowerWords() const
{
	TSet<FString> LowerWords;
	for (const ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E) && !E->AssignedWord.IsEmpty())
		{
			LowerWords.Add(E->AssignedWord.ToLower());
		}
	}
	return LowerWords;
}

ATypeceptorEnemy* ATypeceptorGameMode::FindExactLockedEnemy() const
{
	if (InputBuffer.IsEmpty()) return nullptr;
	for (ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E) && !E->bMissileInbound && !E->bCoreProtectedByParts && E->AssignedWord.Equals(InputBuffer, ESearchCase::IgnoreCase))
		{
			return E;
		}
	}
	return nullptr;
}

ETypeceptorLockState ATypeceptorGameMode::EvaluateEnemyLockState(const ATypeceptorEnemy* Enemy) const
{
	if (!IsValid(Enemy)) return ETypeceptorLockState::Scanning;
	if (Enemy->bMissileInbound) return ETypeceptorLockState::Inbound;
	if (Enemy->bCoreProtectedByParts || InputBuffer.IsEmpty()) return ETypeceptorLockState::Scanning;
	if (Enemy->AssignedWord.Equals(InputBuffer, ESearchCase::IgnoreCase)) return ETypeceptorLockState::Locked;
	if (Enemy->AssignedWord.StartsWith(InputBuffer, ESearchCase::IgnoreCase)) return ETypeceptorLockState::Matching;
	return ETypeceptorLockState::Scanning;
}

bool ATypeceptorGameMode::IsEWJammerActive() const
{
	for (const ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E) && !E->bMissileInbound && E->EnemyKind == ETypeceptorEnemyKind::EWJammer)
		{
			return true;
		}
	}
	return false;
}

float ATypeceptorGameMode::GetAccuracyPercent() const
{
	if (TotalTypedChars <= 0) return 100.0f;
	return FMath::Clamp((static_cast<float>(TotalCorrectChars) / static_cast<float>(TotalTypedChars)) * 100.0f, 0.0f, 100.0f);
}

int32 ATypeceptorGameMode::GetUpgradeRank(ETypeceptorUpgradeId Id) const
{
	if (const int32* Found = InstalledUpgrades.Find(Id))
	{
		return *Found;
	}
	return 0;
}

void ATypeceptorGameMode::PlayUiSound(const TCHAR* SoundAssetPath, float Volume, float Pitch)
{
	if (USoundWave* Snd = LoadObject<USoundWave>(nullptr, SoundAssetPath))
	{
		UGameplayStatics::PlaySound2D(this, Snd, Volume, Pitch);
	}
}

void ATypeceptorGameMode::ShowBanner(const FString& Text, const FLinearColor& Color, float Duration)
{
	StatusBannerText = Text;
	StatusBannerColor = Color;
	StatusBannerTimer = Duration;
}
