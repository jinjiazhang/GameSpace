#include "TypeceptorGameMode.h"
#include "TypeceptorJetPawn.h"
#include "TypeceptorPlayerController.h"
#include "TypeceptorHUD.h"
#include "TypeceptorEnemy.h"
#include "TypeceptorMissile.h"
#include "TypeceptorWordLibrary.h"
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
		// Place fighter jet high above/inside UE5's default VolumetricCloud layer (~1.8 km altitude = 180,000 cm!)
		PlayerJet->SetActorLocation(FVector(0.0f, 0.0f, 180000.0f));
	}

	LastKeyTimestamp = FPlatformTime::Seconds();
	StartNextWave();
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
	for (TActorIterator<ASkyLight> It(World); It; ++It) { bHasSkyLight = true; break; }
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { bHasFog = true; break; }

	if (!bHasSkyAtmo)
	{
		World->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (!bHasCloud)
	{
		World->SpawnActor<AVolumetricCloud>(AVolumetricCloud::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (!SunLightActor.IsValid())
	{
		ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FVector::ZeroVector, FRotator(-24.0f, -38.0f, 0.0f));
		if (Sun && Sun->GetLightComponent())
		{
			UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
			if (DLC)
			{
				DLC->SetMobility(EComponentMobility::Movable);
				DLC->SetAtmosphereSunLight(true);
				DLC->SetIntensity(11.0f);
				DLC->SetLightColor(FLinearColor(1.0f, 0.94f, 0.86f));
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
			Sky->GetLightComponent()->SetIntensity(1.35f);
			Sky->GetLightComponent()->RecaptureSky();
		}
	}
	if (!bHasFog)
	{
		AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
		if (Fog && Fog->GetComponent())
		{
			Fog->GetComponent()->SetFogDensity(0.004f);
			Fog->GetComponent()->SetVolumetricFog(false);
		}
	}
}

void ATypeceptorGameMode::UpdateDynamicSkyLighting(float DeltaSeconds)
{
	if (!SunLightActor.IsValid()) return;
	// Smoothly evolve sun elevation across waves: crisp midday -> golden sunset -> dramatic twilight -> stratosphere dawn!
	const float CyclePhase = FMath::Fmod(static_cast<float>(FMath::Max(0, CurrentWave - 1)), 8.0f);
	float TargetPitch = -28.0f;
	if (CyclePhase < 3.0f) TargetPitch = -26.0f + CyclePhase * 5.0f;       // Golden high sky
	else if (CyclePhase < 5.0f) TargetPitch = -8.0f + (CyclePhase - 3.0f) * 3.2f; // Blazing sunset火烧云!
	else if (CyclePhase < 7.0f) TargetPitch = -2.2f;                      // Dramatic dusk/storm horizon
	else TargetPitch = -18.0f;                                            // Dawn resurgence

	const FRotator CurRot = SunLightActor->GetActorRotation();
	const FRotator NewRot(FMath::FInterpTo(CurRot.Pitch, TargetPitch, DeltaSeconds, 0.45f), CurRot.Yaw + DeltaSeconds * 0.6f, 0.0f);
	SunLightActor->SetActorRotation(NewRot);
}

void ATypeceptorGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (StatusBannerTimer > 0.0f)
	{
		StatusBannerTimer = FMath::Max(0.0f, StatusBannerTimer - DeltaSeconds);
	}

	UpdateDynamicSkyLighting(DeltaSeconds);

	// Clean invalid enemy pointers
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

		// Process staggered SALVO ripple fire!
		if (PendingSalvoTargets.Num() > 0)
		{
			SalvoTickAccum += DeltaSeconds;
			while (SalvoTickAccum >= 0.065f && PendingSalvoTargets.Num() > 0)
			{
				SalvoTickAccum -= 0.065f;
				TWeakObjectPtr<ATypeceptorEnemy> NextTgt = PendingSalvoTargets[0];
				PendingSalvoTargets.RemoveAt(0);
				if (NextTgt.IsValid())
				{
					FireMissileAtEnemy(NextTgt.Get(), true);
				}
			}
		}

		// Check wave completion
		if (ActiveEnemies.Num() == 0 && PendingSalvoTargets.Num() == 0)
		{
			if (PendingWaveDelay < 0.0f)
			{
				PendingWaveDelay = 1.15f;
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

void ATypeceptorGameMode::OnAlphaKeyPressed(TCHAR UpperLetter)
{
	if (UpperLetter < TEXT('A') || UpperLetter > TEXT('Z'))
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();
	const float ReactionDt = FMath::Clamp(static_cast<float>(Now - LastKeyTimestamp), 0.02f, 2.5f);
	LastKeyTimestamp = Now;

	const FString CandidateBuffer = InputBuffer + FString::Chr(UpperLetter);
	TotalTypedChars++;

	// Check if CandidateBuffer matches prefix of ANY active valid target/command in current phase!
	bool bMatchesAnyPrefix = false;
	bool bExactTargetLock = false;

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
					}
				}
			}
		}
		// Also check active Tactical Skill codewords
		static const TPair<FString, ETypeceptorSkillId> SkillWords[] = {
			{ TEXT("FLARE"),  ETypeceptorSkillId::Flare },
			{ TEXT("FOCUS"),  ETypeceptorSkillId::Focus },
			{ TEXT("REPAIR"), ETypeceptorSkillId::Repair },
			{ TEXT("SALVO"),  ETypeceptorSkillId::Salvo }
		};
		for (const auto& Pair : SkillWords)
		{
			if (CanActivateSkill(Pair.Value) && Pair.Key.StartsWith(CandidateBuffer, ESearchCase::IgnoreCase))
			{
				bMatchesAnyPrefix = true;
				if (Pair.Key.Equals(CandidateBuffer, ESearchCase::IgnoreCase))
				{
					bExactTargetLock = true;
				}
			}
		}
	}
	else if (GamePhase == ETypeceptorGamePhase::Upgrading)
	{
		static const FString Choices[3] = { TEXT("ALPHA"), TEXT("BRAVO"), TEXT("CHARLIE") };
		for (int32 i = 0; i < OfferedUpgrades.Num() && i < 3; ++i)
		{
			if (Choices[i].StartsWith(CandidateBuffer, ESearchCase::IgnoreCase))
			{
				bMatchesAnyPrefix = true;
				if (Choices[i].Equals(CandidateBuffer, ESearchCase::IgnoreCase))
				{
					bExactTargetLock = true;
				}
			}
		}
	}
	else if (GamePhase == ETypeceptorGamePhase::GameOver)
	{
		if (FString(TEXT("RETRY")).StartsWith(CandidateBuffer, ESearchCase::IgnoreCase))
		{
			bMatchesAnyPrefix = true;
			bExactTargetLock = FString(TEXT("RETRY")).Equals(CandidateBuffer, ESearchCase::IgnoreCase);
		}
	}

	InputBuffer = CandidateBuffer;

	FTypeceptorKeyStat& Stat = KeyStats.FindOrAdd(UpperLetter);
	Stat.TotalReactionSeconds += ReactionDt;

	if (bMatchesAnyPrefix)
	{
		Stat.TotalHits++;
		TotalCorrectChars++;
		ConsecutiveCleanKeystrokes++;

		// Laser CIWS Roguelite Upgrade: auto-zap an incoming missile every 16 clean keystrokes!
		const int32 CiwsRank = GetUpgradeRank(ETypeceptorUpgradeId::LaserCIWS);
		if (CiwsRank > 0 && GamePhase == ETypeceptorGamePhase::Combat)
		{
			const int32 Threshold = FMath::Max(8, 18 - CiwsRank * 2);
			if (ConsecutiveCleanKeystrokes % Threshold == 0)
			{
				for (ATypeceptorEnemy* E : ActiveEnemies)
				{
					if (IsValid(E) && !E->bMissileInbound && E->EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
					{
						ShowBanner(TEXT("CIWS LASER AUTO-INTERCEPT!"), FLinearColor(1.0f, 0.78f, 0.15f), 1.2f);
						FireMissileAtEnemy(E, true);
						break;
					}
				}
			}
		}

		if (bExactTargetLock && !bHadExactLockLastKey)
		{
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_RadarLockTone.SFX_RadarLockTone"), 0.90f, 1.0f);
		}
		else
		{
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.55f, FMath::FRandRange(0.96f, 1.06f));
		}
	}
	else
	{
		Stat.TotalErrors++;
		ConsecutiveCleanKeystrokes = 0;
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.45f, 0.72f);
	}

	bHadExactLockLastKey = bExactTargetLock;
}

void ATypeceptorGameMode::OnBackspacePressed()
{
	if (InputBuffer.Len() > 0)
	{
		InputBuffer.LeftChopInline(1);
		bHadExactLockLastKey = (FindExactLockedEnemy() != nullptr);
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.45f, 0.85f);
	}
}

void ATypeceptorGameMode::OnClearBufferPressed()
{
	if (InputBuffer.Len() > 0)
	{
		InputBuffer.Empty();
		bHadExactLockLastKey = false;
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"), 0.50f, 0.78f);
	}
}

void ATypeceptorGameMode::OnSpaceLaunchPressed()
{
	if (InputBuffer.IsEmpty())
	{
		return;
	}

	const FString UpperCmd = InputBuffer.ToUpper();
	InputBuffer.Empty();
	bHadExactLockLastKey = false;

	// 1. Game Over Restart Prompt
	if (GamePhase == ETypeceptorGamePhase::GameOver)
	{
		if (UpperCmd == TEXT("RETRY"))
		{
			RestartSortie();
		}
		else
		{
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_LockFail.SFX_LockFail"), 0.7f, 1.0f);
		}
		return;
	}

	// 2. Roguelite Pure-Keyboard Upgrade Selection (ALPHA / BRAVO / CHARLIE + Space)
	if (GamePhase == ETypeceptorGamePhase::Upgrading)
	{
		int32 PickedIdx = -1;
		if (UpperCmd == TEXT("ALPHA")) PickedIdx = 0;
		else if (UpperCmd == TEXT("BRAVO")) PickedIdx = 1;
		else if (UpperCmd == TEXT("CHARLIE")) PickedIdx = 2;

		if (OfferedUpgrades.IsValidIndex(PickedIdx))
		{
			ApplyChosenUpgrade(OfferedUpgrades[PickedIdx]);
		}
		else
		{
			PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_LockFail.SFX_LockFail"), 0.7f, 1.0f);
			ShowBanner(TEXT("TYPE ALPHA / BRAVO / CHARLIE + SPACE"), FLinearColor(1.0f, 0.4f, 0.2f), 1.4f);
		}
		return;
	}

	// 3. Combat Tactical Skill Call-ins (FLARE / FOCUS / REPAIR / SALVO + Space)
	if (TryExecuteTacticalSkill(UpperCmd))
	{
		return;
	}

	// 4. Combat Fox-2 Enemy Word Match!
	ATypeceptorEnemy* MatchedEnemy = nullptr;
	for (ATypeceptorEnemy* Enemy : ActiveEnemies)
	{
		if (IsValid(Enemy) && !Enemy->bMissileInbound && !Enemy->bCoreProtectedByParts && Enemy->AssignedWord.Equals(UpperCmd, ESearchCase::IgnoreCase))
		{
			MatchedEnemy = Enemy;
			break;
		}
	}

	if (MatchedEnemy)
	{
		const int32 WordLen = MatchedEnemy->AssignedWord.Len();
		const TCHAR FirstChar = (WordLen > 0) ? MatchedEnemy->AssignedWord[0] : 0;

		ComboCount++;
		MaxComboCount = FMath::Max(MaxComboCount, ComboCount);
		ConsecutiveCleanLaunches++;

		// Tactical Energy Gain (+Afterburner Overclock upgrade scaling)
		float EnergyGain = 4.5f + WordLen * 1.35f + FMath::Min(ComboCount * 0.22f, 6.0f);
		const int32 OverclockRank = GetUpgradeRank(ETypeceptorUpgradeId::AfterburnerOverclock);
		if (OverclockRank > 0)
		{
			EnergyGain *= (1.0f + 0.40f * OverclockRank);
		}
		TacticalEnergy = FMath::Clamp(TacticalEnergy + EnergyGain, 0.0f, 100.0f);
		Score += WordLen * 100 * (1 + ComboCount / 5);

		// Evasive barrel roll if intercepting an urgent incoming missile!
		if (MatchedEnemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile && PlayerJet.IsValid())
		{
			PlayerJet->TriggerBarrelRoll((MatchedEnemy->GetActorLocation().Y >= 0.0f) ? -1.0f : 1.0f);
			ShowBanner(TEXT("FOX-2 MISSILE INTERCEPTED!"), FLinearColor(0.20f, 0.95f, 1.0f), 1.1f);
		}

		FireMissileAtEnemy(MatchedEnemy, false);

		// Roguelite Upgrade: Initial Resonance (same initial letter consecutive launch)
		if (GetUpgradeRank(ETypeceptorUpgradeId::InitialResonance) > 0 && FirstChar != 0 && FirstChar == LastLockedInitial)
		{
			TacticalEnergy = FMath::Clamp(TacticalEnergy + 15.0f, 0.0f, 100.0f);
			for (ATypeceptorEnemy* Other : ActiveEnemies)
			{
				if (IsValid(Other) && Other != MatchedEnemy)
				{
					Other->ApplyEmpStun(3.0f);
				}
			}
			ShowBanner(FString::Printf(TEXT("'%c' INITIAL RESONANCE - EMP STUN!"), FirstChar), FLinearColor(1.0f, 0.65f, 0.15f), 1.3f);
		}
		LastLockedInitial = FirstChar;

		// Roguelite Upgrade: Twin Pylon Link (7+ letter word launches free bonus micro-missile!)
		if (GetUpgradeRank(ETypeceptorUpgradeId::TwinPylonLink) > 0 && WordLen >= 7)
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

		// Roguelite Upgrade: Hive Micro-Pod (every 4th streak launch fires +1 extra homing missile!)
		if (GetUpgradeRank(ETypeceptorUpgradeId::HiveMicroPod) > 0 && (ConsecutiveCleanLaunches % 4 == 0))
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
		// Mismatched Space pressed -> Auto-Clear Buffer (already cleared above!) + Check Fault Stabilizer!
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_LockFail.SFX_LockFail"), 0.85f, 1.0f);
		ConsecutiveCleanLaunches = 0;
		if (RemainingComboGuards > 0)
		{
			RemainingComboGuards--;
			ShowBanner(TEXT("LOCK FAILED - COMBO GUARDED!"), FLinearColor(0.85f, 0.55f, 1.0f), 1.3f);
		}
		else
		{
			ComboCount = 0;
			ShowBanner(TEXT("NO TARGET LOCK - BUFFER CLEARED"), FLinearColor(1.0f, 0.25f, 0.20f), 1.3f);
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

	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_MissileLaunch.SFX_MissileLaunch"), bFreeBonusMissile ? 0.65f : 0.92f, bFreeBonusMissile ? 1.18f : FMath::FRandRange(0.96f, 1.06f));
}

bool ATypeceptorGameMode::TryExecuteTacticalSkill(const FString& UpperCmd)
{
	if (UpperCmd == TEXT("FLARE") && CanActivateSkill(ETypeceptorSkillId::Flare))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Flare);
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_FlareSalvo.SFX_FlareSalvo"), 1.0f, 1.0f);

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

		// Detonate all enemy IncomingMissiles!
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
			PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + ClearedMissiles * 10.0f * SiphonRank);
		}
		ShowBanner(FString::Printf(TEXT("CHAFF & FLARES DEPLOYED (%d MISSILES CLEARED)"), ClearedMissiles), FLinearColor(1.0f, 0.80f, 0.15f), 2.0f);
		return true;
	}

	if (UpperCmd == TEXT("FOCUS") && CanActivateSkill(ETypeceptorSkillId::Focus))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Focus);
		FocusRemainingSeconds = 6.5f;
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 0.9f, 1.15f);
		ShowBanner(TEXT("CHRONO FOCUS OVERDRIVE - 72% TIME DILATION"), FLinearColor(0.10f, 1.0f, 0.72f), 2.2f);
		return true;
	}

	if (UpperCmd == TEXT("REPAIR") && CanActivateSkill(ETypeceptorSkillId::Repair))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Repair);
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 38.0f);
		if (PlayerJet.IsValid())
		{
			PlayerJet->TriggerShieldFlash(FLinearColor(0.15f, 1.0f, 0.45f));
		}
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 0.95f, 0.95f);
		ShowBanner(TEXT("NANO-SHIELD INTEGRITY RESTORED (+38)"), FLinearColor(0.20f, 1.0f, 0.45f), 1.8f);
		return true;
	}

	if (UpperCmd == TEXT("SALVO") && CanActivateSkill(ETypeceptorSkillId::Salvo))
	{
		TacticalEnergy -= GetSkillEnergyCost(ETypeceptorSkillId::Salvo);
		const int32 MaxTargets = 7 + GetUpgradeRank(ETypeceptorUpgradeId::SalvoExpansion) * 4;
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
		ShowBanner(FString::Printf(TEXT("FOX-3 OMNI-SALVO UNLEASHED (%d LOCKED!)"), Queued), FLinearColor(0.10f, 0.92f, 1.0f), 2.2f);
		return true;
	}

	return false;
}

int32 ATypeceptorGameMode::GetSkillEnergyCost(ETypeceptorSkillId Skill) const
{
	switch (Skill)
	{
	case ETypeceptorSkillId::Flare:  return 32;
	case ETypeceptorSkillId::Focus:  return 48;
	case ETypeceptorSkillId::Repair: return 55;
	case ETypeceptorSkillId::Salvo:  return FMath::Max(45, 80 - GetUpgradeRank(ETypeceptorUpgradeId::SalvoExpansion) * 15);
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
	RemainingComboGuards = GetUpgradeRank(ETypeceptorUpgradeId::FaultStabilizer);

	const int32 AegisRank = GetUpgradeRank(ETypeceptorUpgradeId::ReactiveAegis);
	if (AegisRank > 0)
	{
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 25.0f * AegisRank);
	}

	// Boss Wave every 5th wave!
	if (CurrentWave % 5 == 0)
	{
		ATypeceptorEnemy* Boss = SpawnEnemyUnit(ETypeceptorEnemyKind::ArsenalBoss, FVector(11500.0f, 0.0f, 850.0f));
		if (Boss)
		{
			static const FName BossSockets[] = {
				TEXT("SOCKET_Part_RadarTower"),
				TEXT("SOCKET_Part_MissileBay_L"),
				TEXT("SOCKET_Part_MissileBay_R"),
				TEXT("SOCKET_Part_Engine_L1"),
				TEXT("SOCKET_Part_Engine_R1")
			};
			for (const FName& Sock : BossSockets)
			{
				SpawnEnemyUnit(ETypeceptorEnemyKind::BossSubPart, FVector::ZeroVector, Boss, Sock);
			}
		}
		ShowBanner(FString::Printf(TEXT("WARNING: WAVE %d - ARSENAL SKY CARRIER DETECTED!"), CurrentWave), FLinearColor(1.0f, 0.22f, 0.15f), 3.0f);
		PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_MissileAlertBeep.SFX_MissileAlertBeep"), 0.9f, 0.85f);
		return;
	}

	// Standard / Elite Escalating Wave Formation
	const int32 NumInterceptors = FMath::Clamp(2 + CurrentWave / 2, 2, 6);
	const int32 NumDrones = FMath::Clamp(1 + CurrentWave, 2, 8);
	const int32 NumHeavy = (CurrentWave >= 3) ? FMath::Clamp((CurrentWave - 1) / 2, 1, 2) : 0;
	const int32 NumJammers = (CurrentWave >= 4 && CurrentWave % 2 == 0) ? 1 : 0;

	for (int32 i = 0; i < NumInterceptors; ++i)
	{
		const float SpreadY = (i - (NumInterceptors - 1) * 0.5f) * 1850.0f;
		const float SpreadZ = FMath::FRandRange(-320.0f, 760.0f);
		SpawnEnemyUnit(ETypeceptorEnemyKind::LightInterceptor, FVector(FMath::FRandRange(6400.f, 9200.f), SpreadY, SpreadZ));
	}

	for (int32 i = 0; i < NumDrones; ++i)
	{
		const float SpreadY = FMath::FRandRange(-3600.0f, 3600.0f);
		const float SpreadZ = FMath::FRandRange(-480.0f, 980.0f);
		SpawnEnemyUnit(ETypeceptorEnemyKind::SwarmDrone, FVector(FMath::FRandRange(7200.f, 11200.f), SpreadY, SpreadZ));
	}

	for (int32 i = 0; i < NumHeavy; ++i)
	{
		const float SideY = (i % 2 == 0 ? -1.0f : 1.0f) * 2400.0f;
		SpawnEnemyUnit(ETypeceptorEnemyKind::HeavyGunship, FVector(8800.0f, SideY, 550.0f));
	}

	for (int32 i = 0; i < NumJammers; ++i)
	{
		SpawnEnemyUnit(ETypeceptorEnemyKind::EWJammer, FVector(9600.0f, 0.0f, 1150.0f));
	}

	ShowBanner(FString::Printf(TEXT("WAVE %d - AIRSPACE ENGAGED"), CurrentWave), FLinearColor(0.20f, 0.95f, 1.0f), 2.2f);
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

	const bool bPreReadTrim = (GetUpgradeRank(ETypeceptorUpgradeId::FCSPreReader) > 0) && (FMath::FRand() < 0.35f);
	const FString UniqueWord = FTypeceptorWordLibrary::PickUniqueWord(Kind, CurrentWave, GatherActiveWords(), bPreReadTrim);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATypeceptorEnemy* NewEnemy = World->SpawnActor<ATypeceptorEnemy>(ATypeceptorEnemy::StaticClass(), SpawnLoc, FRotator::ZeroRotator, Params);
	if (NewEnemy)
	{
		NewEnemy->InitializeEnemy(this, Kind, UniqueWord, FormationOffset, CurrentWave, ParentBoss, AttachSocket);
		ActiveEnemies.Add(NewEnemy);
	}
	return NewEnemy;
}

void ATypeceptorGameMode::SpawnEnemyIncomingMissile(const FVector& SpawnWorldPos)
{
	if (GamePhase != ETypeceptorGamePhase::Combat || !PlayerJet.IsValid()) return;

	// Cap simultaneous incoming missiles so screen stays readable and fair
	int32 ActiveMissiles = 0;
	for (const ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E) && E->EnemyKind == ETypeceptorEnemyKind::IncomingMissile) ActiveMissiles++;
	}
	if (ActiveMissiles >= FMath::Min(5, 2 + CurrentWave / 2)) return;

	const FVector RelOffset = SpawnWorldPos - PlayerJet->GetActorLocation();
	SpawnEnemyUnit(ETypeceptorEnemyKind::IncomingMissile, RelOffset);
	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_MissileAlertBeep.SFX_MissileAlertBeep"), 0.72f, 1.0f);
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
			Boom->InitializeExplosion(0.95f, FLinearColor(1.0f, 0.25f, 0.10f));
		}
	}

	ActiveEnemies.Remove(Enemy);
	Enemy->Destroy();

	if (PlayerHull <= 0.0f)
	{
		GamePhase = ETypeceptorGamePhase::GameOver;
		InputBuffer.Empty();
		ShowBanner(TEXT("HULL CRITICAL - TYPE 'RETRY' + SPACE FOR NEW SORTIE"), FLinearColor(1.0f, 0.20f, 0.15f), 5.0f);
	}
	else
	{
		ShowBanner(FString::Printf(TEXT("MISSILE IMPACT! HULL %.0f%%"), PlayerHull), FLinearColor(1.0f, 0.22f, 0.15f), 1.5f);
	}
}

void ATypeceptorGameMode::NotifyEnemyDestroyed(ATypeceptorEnemy* Enemy, const FVector& ImpactPos)
{
	TotalKills++;
	Score += (Enemy && Enemy->EnemyKind == ETypeceptorEnemyKind::ArsenalBoss) ? 5000 : 250;
	ActiveEnemies.Remove(Enemy);
}

void ATypeceptorGameMode::AssignNextStageWord(ATypeceptorEnemy* Enemy)
{
	if (!IsValid(Enemy)) return;
	Enemy->AssignedWord = FTypeceptorWordLibrary::PickUniqueWord(Enemy->EnemyKind, CurrentWave, GatherActiveWords(), false);
	ShowBanner(TEXT("ARMOR SHIELD SHATTERED - NEXT STAGE LOCK READY!"), FLinearColor(1.0f, 0.72f, 0.15f), 1.5f);
}

void ATypeceptorGameMode::EnterUpgradePhase()
{
	GamePhase = ETypeceptorGamePhase::Upgrading;
	InputBuffer.Empty();
	bHadExactLockLastKey = false;
	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 0.95f, 1.0f);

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
		MaxPlayerHull += 25.0f;
		PlayerHull = FMath::Min(MaxPlayerHull, PlayerHull + 25.0f);
	}

	PlayUiSound(TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"), 1.0f, 1.18f);
	ShowBanner(FString::Printf(TEXT("INSTALLED: %s (RANK %d)"), *Chosen.Title, Rank), Chosen.ThemeColor, 2.0f);
	StartNextWave();
}

void ATypeceptorGameMode::RestartSortie()
{
	for (ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E)) E->Destroy();
	}
	ActiveEnemies.Empty();
	PendingSalvoTargets.Empty();
	InstalledUpgrades.Empty();

	CurrentWave = 0;
	MaxPlayerHull = 100.0f;
	PlayerHull = 100.0f;
	TacticalEnergy = 40.0f;
	ComboCount = 0;
	MaxComboCount = 0;
	TotalKills = 0;
	Score = 0;
	CombatElapsedSeconds = 0.0f;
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

TSet<FString> ATypeceptorGameMode::GatherActiveWords() const
{
	TSet<FString> Words;
	for (const ATypeceptorEnemy* E : ActiveEnemies)
	{
		if (IsValid(E) && !E->AssignedWord.IsEmpty())
		{
			Words.Add(E->AssignedWord);
		}
	}
	return Words;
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
