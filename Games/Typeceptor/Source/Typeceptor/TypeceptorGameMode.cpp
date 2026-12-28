#include "TypeceptorGameMode.h"
#include "TypeceptorAssets.h"
#include "TypeceptorScenery.h"
#include "TypeceptorJetPawn.h"
#include "TypeceptorPlayerController.h"
#include "TypeceptorHUD.h"
#include "TypeceptorEnemy.h"
#include "TypeceptorMissile.h"
#include "TypeceptorWordLibrary.h"
#include "TypeceptorSpeech.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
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

	// Preload & root ALL 3D meshes, VFX materials, and audio waves once at startup -> ZERO runtime LoadObject hitches!
	FTypeceptorAssetCache::PreloadAll();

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

	// Spawn 3D Scrolling Sky-Corridor & Dynamic 5-Biome World Director BEFORE Wave 1!
	if (GetWorld() && !IsValid(SkyScenery))
	{
		FActorSpawnParameters SceneryParams;
		SceneryParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SkyScenery = GetWorld()->SpawnActor<ATypeceptorSkyScenery>(ATypeceptorSkyScenery::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SceneryParams);
	}

	// Pre-warm explosion & missile render proxies silently behind the camera so the very first shot has 0.0ms PSO bind delay!
	if (GetWorld() && PlayerJet.IsValid())
	{
		FActorSpawnParameters WarmParams;
		WarmParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ATypeceptorExplosionFX* WarmBoom = GetWorld()->SpawnActor<ATypeceptorExplosionFX>(
			ATypeceptorExplosionFX::StaticClass(),
			PlayerJet->GetActorLocation() + FVector(-4500.0f, 0.0f, -1200.0f),
			FRotator::ZeroRotator,
			WarmParams))
		{
			WarmBoom->InitializeExplosion(0.02f, FLinearColor::Black);
		}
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
#if PLATFORM_IOS || PLATFORM_ANDROID
	GAreScreenMessagesEnabled = false;
#endif
	UWorld* World = GetWorld();
	if (!World) return;

	bool bHasSkyAtmo = false;
	bool bHasCloud = false;
	bool bHasSkyLight = false;
	bool bHasFog = false;

	if (TActorIterator<ASkyAtmosphere> It(World); It) { bHasSkyAtmo = true; }
	if (TActorIterator<AVolumetricCloud> It(World); It)
	{
		bHasCloud = true;
		if (UVolumetricCloudComponent* VCC = It->FindComponentByClass<UVolumetricCloudComponent>())
		{
			// Position dense sunlit sea of clouds right beneath our 1.8km combat altitude (cloud deck 0.45km..1.62km) for thrilling cloud-skimming speed perception!
			VCC->SetLayerBottomAltitude(0.45f);
			VCC->SetLayerHeight(1.17f);
		}
	}
	if (TActorIterator<ADirectionalLight> It(World); It) { SunLightActor = *It; }
	if (TActorIterator<ASkyLight> It(World); It)
	{
		bHasSkyLight = true;
		if (It->GetLightComponent())
		{
			It->GetLightComponent()->SetIntensity(2.8f);
			It->GetLightComponent()->RecaptureSky();
		}
	}
	if (TActorIterator<AExponentialHeightFog> It(World); It) { bHasFog = true; }

	if (!bHasSkyAtmo)
	{
		World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (!bHasCloud)
	{
		if (AVolumetricCloud* NewCloud = World->SpawnActor<AVolumetricCloud>(AVolumetricCloud::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator))
		{
			if (UVolumetricCloudComponent* VCC = NewCloud->FindComponentByClass<UVolumetricCloudComponent>())
			{
				VCC->SetLayerBottomAltitude(0.45f);
				VCC->SetLayerHeight(1.17f);
			}
		}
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
	// Dynamic per-stage sun/fog/biome morphing is driven smoothly by ATypeceptorSkyScenery!
	if (IsValid(SkyScenery) || !SunLightActor.IsValid()) return;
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

			// Steer fighter high-G banking & hunting maneuver toward currently locked or prefix-matched enemy!
			ATypeceptorEnemy* FocusEnemy = FindExactLockedEnemy();
			bool bExactLock = (FocusEnemy != nullptr);
			if (!FocusEnemy && !InputBuffer.IsEmpty())
			{
				for (ATypeceptorEnemy* Cand : ActiveEnemies)
				{
					if (IsValid(Cand) && !Cand->bMissileInbound && !Cand->bCoreProtectedByParts
						&& Cand->AssignedWord.StartsWith(InputBuffer, ESearchCase::IgnoreCase))
					{
						FocusEnemy = Cand;
						break;
					}
				}
			}

			if (FocusEnemy)
			{
				PlayerJet->SetCombatFocusOffset(FocusEnemy->GetActorLocation() - PlayerJet->GetActorLocation(), true, bExactLock);
			}
			else
			{
				PlayerJet->SetCombatFocusOffset(FVector(4800.0f, 0.0f, 360.0f), false, false);
			}
		}

		// All enemy fighters MUST be shot down by typing complete words! (Zero auto-shooting wingman free kills)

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

		// Stream multi-squadron reinforcements smoothly so every stage has 10~30+ words without crowding the screen!
		TickWaveReinforcements(DeltaSeconds);

		if (WaveSpawnedCount >= WaveTotalQuota && ActiveEnemies.Num() == 0 && PendingSalvoTargets.Num() == 0)
		{
			if (PendingWaveDelay < 0.0f)
			{
				PendingWaveDelay = 1.25f;
				if (PlayerJet.IsValid())
				{
					PlayerJet->TriggerSupersonicBurst(1.8f);
				}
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
		// Only 1 emergency defensive countermeasure ("flare") exists — zero auto-kill props!
		if (CanActivateSkill(ETypeceptorSkillId::Flare) && FString(TEXT("flare")).StartsWith(CandidateBuffer, ESearchCase::IgnoreCase))
		{
			bMatchesAnyPrefix = true;
			if (FString(TEXT("flare")).Equals(CandidateBuffer, ESearchCase::IgnoreCase))
			{
				bExactTargetLock = true;
				WordToPronounce = TEXT("flare");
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
			ShowBanner(TEXT("请用鼠标直接点击强化卡片，或按数字键 1 / 2 / 3 选择！"), FLinearColor(1.0f, 0.65f, 0.20f), 1.8f);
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

		float EnergyGain = 5.0f + WordLen * 1.4f;
		const int32 OverclockRank = GetUpgradeRank(ETypeceptorUpgradeId::AfterburnerOverclock);
		if (OverclockRank > 0)
		{
			EnergyGain *= (1.0f + 0.45f * OverclockRank);
		}
		TacticalEnergy = FMath::Clamp(TacticalEnergy + EnergyGain, 0.0f, 100.0f);

		int32 WordScore = WordLen * 100 * (1 + ComboCount / 4);
		if (OverclockRank > 0)
		{
			WordScore = FMath::RoundToInt(WordScore * (1.0f + 0.35f * OverclockRank));
		}

		if (!MatchedEnemy->ChineseMeaning.IsEmpty())
		{
			ShowBanner(FString::Printf(TEXT("霹雳-15 发射！ %s  =  %s"), *MatchedEnemy->AssignedWord, *MatchedEnemy->ChineseMeaning), FLinearColor(0.32f, 0.96f, 0.68f), 1.6f);
		}

		if (PlayerJet.IsValid() && (MatchedEnemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile || (ComboCount > 0 && ComboCount % 4 == 0)))
		{
			PlayerJet->TriggerBarrelRoll((MatchedEnemy->GetActorLocation().Y >= PlayerJet->GetActorLocation().Y) ? 1.0f : -1.0f);
		}

		FireMissileAtEnemy(MatchedEnemy, false);

		// Realistic J-20 Avionics Word-Typing Rewards (ZERO free auto-kill missiles; rewards full-word accuracy!)
		if (GetUpgradeRank(ETypeceptorUpgradeId::InitialResonance) > 0 && FirstChar != 0 && FirstChar == LastLockedInitial)
		{
			WordScore *= 2;
			TacticalEnergy = FMath::Clamp(TacticalEnergy + 20.0f, 0.0f, 100.0f);
			ShowBanner(FString::Printf(TEXT("同首字母 '%c' 火控锁频！双倍得分 & 热诱充能 +20"), FirstChar), FLinearColor(1.0f, 0.78f, 0.22f), 1.6f);
		}
		Score += WordScore;
		LastLockedInitial = FirstChar;

		const int32 AesaRank = GetUpgradeRank(ETypeceptorUpgradeId::TwinPylonLink);
		if (AesaRank > 0 && WordLen >= 5)
		{
			PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 10.0f * AesaRank);
		}

		const int32 AutoRepairRank = GetUpgradeRank(ETypeceptorUpgradeId::HiveMicroPod);
		if (AutoRepairRank > 0 && (ConsecutiveCleanLaunches % 3 == 0))
		{
			PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 12.0f * AutoRepairRank);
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
		if (SiphonRank > 0)
		{
			PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 20.0f * SiphonRank);
		}
		ShowBanner(FString::Printf(TEXT("红外热诱干扰弹释放！已偏转诱爆 %d 枚来袭导弹"), ClearedMissiles), FLinearColor(1.0f, 0.80f, 0.18f), 2.0f);
		return true;
	}

	return false;
}

int32 ATypeceptorGameMode::GetSkillEnergyCost(ETypeceptorSkillId Skill) const
{
	return 80;
}

bool ATypeceptorGameMode::CanActivateSkill(ETypeceptorSkillId Skill) const
{
	// Only 1 realistic defensive countermeasure (Flare) exists; all enemy fighters must be defeated by typing complete words!
	return Skill == ETypeceptorSkillId::Flare
		&& GamePhase == ETypeceptorGamePhase::Combat
		&& TacticalEnergy >= static_cast<float>(GetSkillEnergyCost(ETypeceptorSkillId::Flare));
}

FString ATypeceptorGameMode::GetCurrentBiomeName() const
{
	return ATypeceptorSkyScenery::GetBiomeNameForWave(FMath::Max(1, CurrentWave));
}

void ATypeceptorGameMode::StartNextWave()
{
	CurrentWave++;
	GamePhase = ETypeceptorGamePhase::Combat;
	InputBuffer.Empty();
	bHadExactLockLastKey = false;
	RemainingComboGuards = GetUpgradeRank(ETypeceptorUpgradeId::FaultStabilizer) * 2;
	WaveSpawnedCount = 0;
	WaveClearedCount = 0;
	ReinforceSpawnTimer = 0.45f;

	if (IsValid(SkyScenery))
	{
		SkyScenery->TransitionToWaveBiome(CurrentWave, CurrentWave == 1);
	}

	const int32 AegisRank = GetUpgradeRank(ETypeceptorUpgradeId::ReactiveAegis);
	if (AegisRank > 0)
	{
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 30.0f * AegisRank);
	}

	const FString BiomeTitle = ATypeceptorSkyScenery::GetBiomeNameForWave(CurrentWave);
	const FString BiomeSub = ATypeceptorSkyScenery::GetBiomeSubtitleForWave(CurrentWave);

	// Boss Wave every 5th wave: Arsenal Sky Carrier + multi-squadron escort fighters (14~18+ words total!)
	if (CurrentWave % 5 == 0)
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

		const int32 EscortCount = 8 + (CurrentWave / 5) * 2;
		WaveTotalQuota = 1 + BossSockets.Num() + EscortCount;
		WaveMaxConcurrent = 3; // Boss + up to 2 active escort aircraft at a time

		ATypeceptorEnemy* Boss = SpawnEnemyUnit(ETypeceptorEnemyKind::ArsenalBoss, FVector(11500.0f, 0.0f, 1050.0f));
		WaveSpawnedCount++;
		if (Boss)
		{
			for (const FName& Sock : BossSockets)
			{
				SpawnEnemyUnit(ETypeceptorEnemyKind::BossSubPart, FVector::ZeroVector, Boss, Sock);
				WaveSpawnedCount++;
			}
		}
		ShowBanner(FString::Printf(TEXT("第 %d 关 【%s】：%s！"), CurrentWave, *BiomeTitle, *BiomeSub), FLinearColor(1.0f, 0.38f, 0.20f), 3.4f);
		return;
	}

	// Rich Vocabulary Volume per Stage + Gentle Kid-Friendly Concurrent Screen Limit!
	// Wave 1: 10 words total (max 3 planes at once, 2 initially)
	// Wave 2: 14 words total (max 3 planes at once)
	// Wave 3: 17 words total (max 4 planes at once)
	// Wave 4: 20 words total (max 4 planes at once)
	// Wave 6+: 21 -> 24 -> 27 -> 30 -> 34 words total (max 4~5 planes at once)
	int32 InitialBatch = 2;
	if (CurrentWave == 1)
	{
		WaveTotalQuota = 10;
		WaveMaxConcurrent = 3;
		InitialBatch = 2;
	}
	else if (CurrentWave == 2)
	{
		WaveTotalQuota = 14;
		WaveMaxConcurrent = 3;
		InitialBatch = 3;
	}
	else if (CurrentWave == 3)
	{
		WaveTotalQuota = 17;
		WaveMaxConcurrent = 4;
		InitialBatch = 3;
	}
	else if (CurrentWave == 4)
	{
		WaveTotalQuota = 20;
		WaveMaxConcurrent = 4;
		InitialBatch = 3;
	}
	else
	{
		WaveTotalQuota = FMath::Min(34, 18 + (CurrentWave - 5) * 3);
		WaveMaxConcurrent = (CurrentWave <= 7) ? 4 : 5;
		InitialBatch = 4;
	}

	for (int32 i = 0; i < InitialBatch && WaveSpawnedCount < WaveTotalQuota; ++i)
	{
		SpawnNextReinforcementAircraft(i);
	}

	ShowBanner(FString::Printf(TEXT("第 %d 关 【%s】 — %s （目标：%d 架敌机）"),
		CurrentWave, *BiomeTitle, *BiomeSub, WaveTotalQuota), FLinearColor(0.25f, 0.96f, 1.0f), 3.2f);
}

void ATypeceptorGameMode::TickWaveReinforcements(float DeltaSeconds)
{
	if (WaveSpawnedCount >= WaveTotalQuota)
	{
		return;
	}

	int32 ConcurrentAircraft = 0;
	for (const ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E) && E->EnemyKind != ETypeceptorEnemyKind::IncomingMissile && E->EnemyKind != ETypeceptorEnemyKind::BossSubPart)
		{
			ConcurrentAircraft++;
		}
	}

	if (ConcurrentAircraft >= WaveMaxConcurrent)
	{
		return;
	}

	// If screen is empty (player cleared current squad fast!), bring next fighter in within 0.35s!
	const float NeededDelay = (ConcurrentAircraft == 0) ? 0.30f : 0.95f;
	ReinforceSpawnTimer += DeltaSeconds;
	if (ReinforceSpawnTimer >= NeededDelay)
	{
		ReinforceSpawnTimer = 0.0f;
		SpawnNextReinforcementAircraft(ReinforceLaneCounter);
	}
}

void ATypeceptorGameMode::SpawnNextReinforcementAircraft(int32 SlotHint)
{
	if (WaveSpawnedCount >= WaveTotalQuota)
	{
		return;
	}

	// 5 well-separated mid/long-range BVR-to-WVR dogfight lanes across the forward sky!
	// Perspective-scaled Y & Z keep screen spread wide and clean while 3D aircraft fly at realistic combat range.
	static const float LaneY[5] = { -3350.0f, 3350.0f, 0.0f, -1900.0f, 1900.0f };
	static const float LaneZ[5] = { 480.0f, 620.0f, 980.0f, 1180.0f, 1100.0f };
	static const float LaneX[5] = { 8600.0f, 9100.0f, 10200.0f, 9550.0f, 10600.0f };

	bool bPortraitViewport = false;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D ViewportSize(1920.0f, 1080.0f);
		GEngine->GameViewport->GetViewportSize(ViewportSize);
		bPortraitViewport = (ViewportSize.Y > ViewportSize.X && ViewportSize.X > 1.0f);
	}

	const float LateralScale = bPortraitViewport ? 0.56f : 1.0f;
	const float VerticalBoost = bPortraitViewport ? 280.0f : 0.0f;
	const int32 Lane = FMath::Abs(ReinforceLaneCounter++) % 5;
	FVector Offset(
		LaneX[Lane] + FMath::FRandRange(-280.f, 340.f),
		(LaneY[Lane] + FMath::FRandRange(-240.f, 240.f)) * LateralScale,
		LaneZ[Lane] + VerticalBoost + FMath::FRandRange(-85.f, 110.f));

	int32 NumActiveHeavy = 0;
	int32 NumActiveJammer = 0;
	for (const ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (!IsValid(E)) continue;
		if (E->EnemyKind == ETypeceptorEnemyKind::HeavyGunship) NumActiveHeavy++;
		if (E->EnemyKind == ETypeceptorEnemyKind::EWJammer) NumActiveJammer++;
	}

	ETypeceptorEnemyKind ChosenKind = ETypeceptorEnemyKind::LightInterceptor;
	const float Roll = FMath::FRand();

	if (CurrentWave <= 2)
	{
		ChosenKind = ETypeceptorEnemyKind::LightInterceptor;
	}
	else if (CurrentWave <= 5)
	{
		ChosenKind = (Roll < 0.30f) ? ETypeceptorEnemyKind::SwarmDrone : ETypeceptorEnemyKind::LightInterceptor;
	}
	else if (CurrentWave <= 7)
	{
		if (NumActiveHeavy < 1 && Roll < 0.18f) ChosenKind = ETypeceptorEnemyKind::HeavyGunship;
		else if (Roll < 0.48f) ChosenKind = ETypeceptorEnemyKind::SwarmDrone;
		else ChosenKind = ETypeceptorEnemyKind::LightInterceptor;
	}
	else
	{
		if (NumActiveJammer < 1 && Roll < 0.14f)
		{
			ChosenKind = ETypeceptorEnemyKind::EWJammer;
			Offset.Z = 940.0f;
		}
		else if (NumActiveHeavy < 1 && Roll < 0.32f)
		{
			ChosenKind = ETypeceptorEnemyKind::HeavyGunship;
		}
		else if (Roll < 0.62f)
		{
			ChosenKind = ETypeceptorEnemyKind::SwarmDrone;
		}
		else
		{
			ChosenKind = ETypeceptorEnemyKind::LightInterceptor;
		}
	}

	if (SpawnEnemyUnit(ChosenKind, Offset))
	{
		WaveSpawnedCount++;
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

	if (Enemy->EnemyKind != ETypeceptorEnemyKind::IncomingMissile)
	{
		WaveClearedCount = FMath::Min(WaveTotalQuota, WaveClearedCount + 1);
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
	if (Enemy && Enemy->EnemyKind != ETypeceptorEnemyKind::IncomingMissile)
	{
		WaveClearedCount = FMath::Min(WaveTotalQuota, WaveClearedCount + 1);
	}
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
		MaxPlayerHull += 35.0f;
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 35.0f);
	}
	else if (Chosen.Id == ETypeceptorUpgradeId::SalvoExpansion)
	{
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 45.0f);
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
	// J-20 EOTS Electro-Optical Targeting System upgrade completely counters E-2D radar jamming!
	if (GetUpgradeRank(ETypeceptorUpgradeId::FCSPreReader) > 0)
	{
		return false;
	}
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
	if (!SoundAssetPath) return;

	// Fast O(1) lookup against preloaded sound cache -> ZERO synchronous LoadObject disk hitches!
	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();
	USoundWave* Snd = nullptr;
	if (FCString::Strstr(SoundAssetPath, TEXT("SFX_KeyClick")))               Snd = Assets.SfxKeyClick;
	else if (FCString::Strstr(SoundAssetPath, TEXT("SFX_RadarLockTone")))     Snd = Assets.SfxRadarLock;
	else if (FCString::Strstr(SoundAssetPath, TEXT("SFX_LockFail")))          Snd = Assets.SfxLockFail;
	else if (FCString::Strstr(SoundAssetPath, TEXT("SFX_MissileLaunch")))     Snd = Assets.SfxMissileLaunch;
	else if (FCString::Strstr(SoundAssetPath, TEXT("SFX_ExplosionAirburst"))) Snd = Assets.SfxExplosion;
	else if (FCString::Strstr(SoundAssetPath, TEXT("SFX_MissileAlertBeep")))  Snd = Assets.SfxMissileAlert;
	else if (FCString::Strstr(SoundAssetPath, TEXT("SFX_FlareSalvo")))        Snd = Assets.SfxFlareSalvo;
	else if (FCString::Strstr(SoundAssetPath, TEXT("SFX_TacticalUpgrade")))   Snd = Assets.SfxUpgrade;

	if (Snd)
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
