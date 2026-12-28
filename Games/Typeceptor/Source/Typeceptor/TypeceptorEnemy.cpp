#include "TypeceptorEnemy.h"
#include "TypeceptorAssets.h"
#include "TypeceptorGameMode.h"
#include "TypeceptorJetPawn.h"
#include "TypeceptorMissile.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/**
	 * Aerodynamic BFM (Basic Fighter Maneuvers) state per enemy aircraft.
	 * Replaces Lissajous sine-wave jitter & uncoordinated yawing with authentic coordinated turns:
	 *   1. Nose aligns strictly with true 3D airspeed vector + G-loaded Angle of Attack (zero crabbing/sideslip).
	 *   2. Bank angle (phi) is driven by lateral centripetal acceleration atan2(a_y, a_z + g_eff) -> Roll-Before-Pull!
	 *   3. Critically-damped waypoint transitions produce crisp military cruise holds, S-turns, Yo-Yos & defensive breaks.
	 */
	struct FEnemyDogfightState
	{
		bool bKinematicsInitialized = false;
		FVector CurrentRelPos = FVector::ZeroVector;
		FVector CurrentRelVel = FVector::ZeroVector;
		FVector SmoothedRelAcc = FVector::ZeroVector;
		FVector TargetWaypoint = FVector::ZeroVector;

		float SmoothedBankDeg = 0.0f;
		float SmoothedAoADeg = 2.0f;

		float ManeuverTimer = 2.5f;
		float DefensiveBreakCooldown = 4.5f;
		int32 LastSeenMatchedChars = 0;
		int32 ManeuverCycle = 0;

		// Missile trajectory state (Over-the-shoulder LOAL launch arc -> proportional navigation homing)
		FVector MissileLaunchWorldPos = FVector::ZeroVector;
		FVector MissilePrevWorldPos = FVector::ZeroVector;
		FVector LastTrailPos = FVector::ZeroVector;
		float MissileRollDeg = 0.0f;
		TWeakObjectPtr<ATypeceptorSmokeTrailFX> RedMissileTrail;
	};

	TMap<TWeakObjectPtr<const ATypeceptorEnemy>, FEnemyDogfightState> GEnemyStates;

	void CleanupEnemyTrail(const ATypeceptorEnemy* Enemy)
	{
		if (FEnemyDogfightState* St = GEnemyStates.Find(Enemy))
		{
			if (St->RedMissileTrail.IsValid())
			{
				St->RedMissileTrail->DetachAndFade();
			}
			GEnemyStates.Remove(Enemy);
		}
	}

	bool IsPortraitGameViewport()
	{
		if (GEngine && GEngine->GameViewport)
		{
			FVector2D VpSize(1920.0f, 1080.0f);
			GEngine->GameViewport->GetViewportSize(VpSize);
			return (VpSize.Y > VpSize.X && VpSize.X > 1.0f);
		}
		return false;
	}

	/**
	 * Computes true coordinated fixed-wing orientation quaternion from airspeed vector and relative acceleration:
	 *   FinalQuat = PathOrientation(V_air) * Roll(BankPhi) * LocalPitchUp(AngleOfAttack)
	 */
	FQuat SolveCoordinatedFighterOrientation(
		const FVector& AirspeedVec,
		const FVector& RelAcc,
		float MaxBankDeg,
		float RollResponseRate,
		float BaseTrimAoADeg,
		float MaxExtraAoADeg,
		float Dt,
		float& InOutBankDeg,
		float& InOutAoADeg)
	{
		constexpr float kEffectiveGravity = 1250.0f; // Tuned visual G-reference (cm/s^2) matching combat airspeed scale

		const FVector ForwardDir = AirspeedVec.GetSafeNormal(SMALL_NUMBER, FVector::ForwardVector);
		const FQuat PathQuat = ForwardDir.ToOrientationQuat();

		const float EffectiveUpLift = FMath::Max(RelAcc.Z + kEffectiveGravity, kEffectiveGravity * 0.28f);
		const float RawBankRad = FMath::Atan2(RelAcc.Y, EffectiveUpLift);
		const float TargetBankDeg = FMath::Clamp(FMath::RadiansToDegrees(RawBankRad), -MaxBankDeg, MaxBankDeg);

		const float TotalLiftAccel = FVector(0.0f, RelAcc.Y, EffectiveUpLift).Size();
		const float GLoad = FMath::Max(1.0f, TotalLiftAccel / kEffectiveGravity);
		const float TargetAoADeg = BaseTrimAoADeg + FMath::Clamp((GLoad - 1.0f) * 5.2f, 0.0f, MaxExtraAoADeg);

		InOutBankDeg = FMath::FInterpTo(InOutBankDeg, TargetBankDeg, Dt, RollResponseRate);
		InOutAoADeg = FMath::FInterpTo(InOutAoADeg, TargetAoADeg, Dt, 6.0f);

		const FQuat BankQuat = FRotator(0.0f, 0.0f, InOutBankDeg).Quaternion();
		const FQuat AoAQuat = FRotator(InOutAoADeg, 0.0f, 0.0f).Quaternion();
		return PathQuat * BankQuat * AoAQuat;
	}
}

ATypeceptorEnemy::ATypeceptorEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	RootPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RootPivot"));
	SetRootComponent(RootPivot);

	EnemyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EnemyMesh"));
	EnemyMesh->SetupAttachment(RootPivot);
	EnemyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EnemyMesh->PrimaryComponentTick.bCanEverTick = false;

	ShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldMesh"));
	ShieldMesh->SetupAttachment(EnemyMesh);
	ShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldMesh->SetCastShadow(false);
	ShieldMesh->bDisallowNanite = true;
	ShieldMesh->SetVisibility(false);
	ShieldMesh->PrimaryComponentTick.bCanEverTick = false;

	ThrusterConeLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThrusterConeLeft"));
	ThrusterConeLeft->SetupAttachment(EnemyMesh);
	ThrusterConeLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThrusterConeLeft->SetCastShadow(false);
	ThrusterConeLeft->bDisallowNanite = true;
	ThrusterConeLeft->SetVisibility(false);
	ThrusterConeLeft->PrimaryComponentTick.bCanEverTick = false;

	ThrusterConeRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThrusterConeRight"));
	ThrusterConeRight->SetupAttachment(EnemyMesh);
	ThrusterConeRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThrusterConeRight->SetCastShadow(false);
	ThrusterConeRight->bDisallowNanite = true;
	ThrusterConeRight->SetVisibility(false);
	ThrusterConeRight->PrimaryComponentTick.bCanEverTick = false;
}

void ATypeceptorEnemy::BeginPlay()
{
	Super::BeginPlay();
	PhaseSeed = FMath::FRandRange(0.0f, 6.28318f);

	for (auto It = GEnemyStates.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			if (It.Value().RedMissileTrail.IsValid())
			{
				It.Value().RedMissileTrail->DetachAndFade();
			}
			It.RemoveCurrent();
		}
	}
}

void ATypeceptorEnemy::InitializeEnemy(
	ATypeceptorGameMode* InGameMode,
	ETypeceptorEnemyKind InKind,
	const FTypeceptorWordEntry& InWordEntry,
	const FVector& InFormationOffset,
	int32 InWaveNumber,
	ATypeceptorEnemy* InParentBoss,
	FName InAttachSocket)
{
	OwnerGameMode = InGameMode;
	EnemyKind = InKind;
	AssignedWord = InWordEntry.Word;
	ChineseMeaning = InWordEntry.ChineseMeaning;
	FormationOffset = InFormationOffset;
	SpawnWave = static_cast<float>(InWaveNumber);
	ParentBoss = InParentBoss;
	bMissileInbound = false;
	RemainingStages = 1;

	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();
	UStaticMesh* ChosenMesh = Assets.EnemyInterceptorMesh;

	FEnemyDogfightState& St = GEnemyStates.FindOrAdd(this);
	St = FEnemyDogfightState();
	St.TargetWaypoint = InFormationOffset;
	St.ManeuverTimer = FMath::FRandRange(2.4f, 4.6f);
	St.DefensiveBreakCooldown = FMath::FRandRange(2.0f, 4.5f);
	St.ManeuverCycle = FMath::RandHelper(4);
	St.MissileRollDeg = FMath::FRandRange(-25.0f, 25.0f);

	// Authentic BFM squadron entry: high-speed wingman overtake OR descending high-cloud split-in with real initial velocity!
	if (InKind == ETypeceptorEnemyKind::LightInterceptor || InKind == ETypeceptorEnemyKind::HeavyGunship || InKind == ETypeceptorEnemyKind::EWJammer)
	{
		const float SideSign = (InFormationOffset.Y >= 0.0f) ? 1.0f : -1.0f;
		if (InKind != ETypeceptorEnemyKind::EWJammer && FMath::FRand() < 0.52f)
		{
			// High-speed wing overtake from rear flank, decelerating smoothly into distant forward combat slot
			St.CurrentRelPos = FVector(-1200.0f, SideSign * FMath::FRandRange(1650.0f, 2450.0f), InFormationOffset.Z + FMath::FRandRange(-160.0f, 220.0f));
			St.CurrentRelVel = FVector(7800.0f, -SideSign * 520.0f, 0.0f);
		}
		else
		{
			// Shallow tactical descent from high cloud deck ahead, banking cleanly into slot
			St.CurrentRelPos = InFormationOffset + FVector(4600.0f, SideSign * 1650.0f, 2100.0f);
			St.CurrentRelVel = FVector(-2450.0f, -SideSign * 780.0f, -920.0f);
		}
		St.bKinematicsInitialized = true;
	}
	else if (InKind == ETypeceptorEnemyKind::SwarmDrone)
	{
		// F-16C enters far ahead in same +X direction and begins tactical scissors closure
		St.CurrentRelPos = InFormationOffset + FVector(2600.0f, 0.0f, 340.0f);
		St.CurrentRelVel = FVector(-850.0f, 0.0f, -140.0f);
		St.bKinematicsInitialized = true;
	}
	else
	{
		St.CurrentRelPos = InFormationOffset;
		St.CurrentRelVel = FVector::ZeroVector;
		St.bKinematicsInitialized = true;
	}

	switch (EnemyKind)
	{
	case ETypeceptorEnemyKind::SwarmDrone:
		// F-16C Fighting Falcon (战隼轻型主力战机)
		ChosenMesh = Assets.SwarmDroneMesh;
		EnemyMesh->SetRelativeScale3D(FVector(1.32f));
		CloseDuration = FMath::Max(14.0f, 28.0f - InWaveNumber * 0.9f);
		break;

	case ETypeceptorEnemyKind::LightInterceptor:
		// 50/50 Multi-Nation 5th-Gen Air-Superiority Mainline Fighters: F-22A Raptor & Sukhoi Su-57!
		ChosenMesh = (Assets.EnemySu57Mesh && FMath::FRand() < 0.48f) ? Assets.EnemySu57Mesh : Assets.EnemyInterceptorMesh;
		EnemyMesh->SetRelativeScale3D(FVector(1.26f));
		AttackCooldown = FMath::Max(11.0f, 20.0f - InWaveNumber * 0.65f);
		AttackTimer = FMath::FRandRange(0.0f, AttackCooldown * 0.35f);
		break;

	case ETypeceptorEnemyKind::IncomingMissile:
		ChosenMesh = Assets.MissileMesh;
		EnemyMesh->SetRelativeScale3D(FVector(1.65f));
		CloseDuration = FMath::Max(9.5f, 14.5f - InWaveNumber * 0.30f);
		St.MissileLaunchWorldPos = GetActorLocation();
		St.MissilePrevWorldPos = GetActorLocation();
		if (GetWorld())
		{
			FActorSpawnParameters TrailParams;
			TrailParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ATypeceptorSmokeTrailFX* RedTrail = GetWorld()->SpawnActor<ATypeceptorSmokeTrailFX>(ATypeceptorSmokeTrailFX::StaticClass(), GetActorLocation(), FRotator::ZeroRotator, TrailParams))
			{
				RedTrail->InitializeTrail(true);
				St.RedMissileTrail = RedTrail;
				St.LastTrailPos = GetActorLocation();
			}
		}
		break;

	case ETypeceptorEnemyKind::HeavyGunship:
		// F-15EX Eagle II (重型双发主力战机 — 2-stage reinforced titanium airframe!)
		ChosenMesh = Assets.HeavyGunshipMesh;
		EnemyMesh->SetRelativeScale3D(FVector(1.30f));
		RemainingStages = 2;
		AttackCooldown = FMath::Max(12.5f, 19.0f - InWaveNumber * 0.50f);
		AttackTimer = AttackCooldown * 0.30f;
		break;

	case ETypeceptorEnemyKind::EWJammer:
		// E-2D Advanced Hawkeye AWACS (鹰眼舰载预警电子战机)
		ChosenMesh = Assets.EWJammerMesh;
		EnemyMesh->SetRelativeScale3D(FVector(1.20f));
		AttackCooldown = 14.0f;
		break;

	case ETypeceptorEnemyKind::ArsenalBoss:
		// Northrop B-2A Spirit Flying-Wing Stealth Strategic Bomber Boss (B-2 幽灵隐身战略轰炸机)
		ChosenMesh = Assets.BossHullMesh;
		EnemyMesh->SetRelativeScale3D(FVector(1.18f));
		RemainingStages = 2;
		bCoreProtectedByParts = true;
		AttackCooldown = 15.0f;
		break;

	case ETypeceptorEnemyKind::BossSubPart:
		EnemyMesh->SetRelativeScale3D(FVector(1.05f));
		if (InAttachSocket.ToString().Contains(TEXT("Radar")))
		{
			ChosenMesh = Assets.BossRadarMesh;
		}
		else if (InAttachSocket.ToString().Contains(TEXT("MissileBay")))
		{
			ChosenMesh = Assets.BossMissileBayMesh;
		}
		else
		{
			ChosenMesh = Assets.BossEngineMesh;
		}
		break;
	}

	if (ChosenMesh)
	{
		EnemyMesh->SetStaticMesh(ChosenMesh);
	}

	if (EnemyKind == ETypeceptorEnemyKind::IncomingMissile && Assets.MatEmissiveRed)
	{
		if (EnemyMesh->GetNumMaterials() >= 4)
		{
			EnemyMesh->SetMaterial(3, Assets.MatEmissiveRed);
		}
	}

	// Attach realistic hydrocarbon Mach-diamond thruster plumes (skip turboprop E-2D AWACS!)
	if (Assets.AfterburnerConeMesh && EnemyKind != ETypeceptorEnemyKind::EWJammer)
	{
		UMaterialInterface* RedFlame = Assets.MatAfterburnerRed;
		auto ApplyAllSlots = [](UStaticMeshComponent* Comp, UMaterialInterface* Mat)
		{
			if (!Comp || !Mat) return;
			for (int32 m = 0; m < FMath::Max(1, Comp->GetNumMaterials()); ++m)
			{
				Comp->SetMaterial(m, Mat);
			}
		};

		if (EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
		{
			ThrusterConeLeft->SetStaticMesh(Assets.AfterburnerConeMesh);
			ThrusterConeLeft->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Trail"));
			ThrusterConeLeft->SetRelativeScale3D(FVector(0.55f, 0.36f, 0.36f));
			ApplyAllSlots(ThrusterConeLeft, RedFlame);
			ThrusterConeLeft->SetVisibility(true);
		}
		else if (EnemyKind == ETypeceptorEnemyKind::SwarmDrone || (EnemyKind == ETypeceptorEnemyKind::BossSubPart && EnemyMesh->DoesSocketExist(TEXT("SOCKET_Afterburner"))))
		{
			ThrusterConeLeft->SetStaticMesh(Assets.AfterburnerConeMesh);
			ThrusterConeLeft->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Afterburner"));
			ThrusterConeLeft->SetRelativeScale3D(FVector(0.75f, 0.72f, 0.72f));
			ApplyAllSlots(ThrusterConeLeft, RedFlame);
			ThrusterConeLeft->SetVisibility(true);
		}
		else if (EnemyMesh->DoesSocketExist(TEXT("SOCKET_Afterburner_L")))
		{
			ThrusterConeLeft->SetStaticMesh(Assets.AfterburnerConeMesh);
			ThrusterConeLeft->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Afterburner_L"));
			ThrusterConeLeft->SetRelativeScale3D(FVector(0.78f, 0.76f, 0.76f));
			ThrusterConeRight->SetStaticMesh(Assets.AfterburnerConeMesh);
			ThrusterConeRight->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Afterburner_R"));
			ThrusterConeRight->SetRelativeScale3D(FVector(0.78f, 0.76f, 0.76f));
			ApplyAllSlots(ThrusterConeLeft, RedFlame);
			ApplyAllSlots(ThrusterConeRight, RedFlame);
			ThrusterConeLeft->SetVisibility(true);
			ThrusterConeRight->SetVisibility(true);
		}
	}

	// Keep sci-fi energy bubble hidden so F-15EX renders with pure realistic military steel aesthetic!
	ShieldMesh->SetVisibility(false);

	if (EnemyKind == ETypeceptorEnemyKind::BossSubPart && InParentBoss && InParentBoss->EnemyMesh)
	{
		AttachToComponent(InParentBoss->EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, InAttachSocket);
		InParentBoss->AliveSubPartCount++;
	}
}

void ATypeceptorEnemy::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ATypeceptorGameMode* GM = OwnerGameMode.Get();
	if (!GM || GM->GetGamePhase() != ETypeceptorGamePhase::Combat)
	{
		return;
	}

	ATypeceptorJetPawn* PlayerJet = GM->GetPlayerJet();
	if (!PlayerJet)
	{
		return;
	}

	const float ClampedDt = FMath::Clamp(DeltaTime, 0.001f, 0.05f);
	const float EcmSlow = 1.0f / (1.0f + 0.18f * GM->GetUpgradeRank(ETypeceptorUpgradeId::LaserCIWS));
	const float TimeScale = GM->GetEnemyTimeScale() * EcmSlow;
	const float ScaledDt = ClampedDt * TimeScale;

	if (EmpStunRemaining > 0.0f)
	{
		EmpStunRemaining -= ClampedDt;
		if (EnemyKind != ETypeceptorEnemyKind::BossSubPart)
		{
			FEnemyDogfightState& StunSt = GEnemyStates.FindOrAdd(this);
			const FVector BasePos = StunSt.bKinematicsInitialized ? StunSt.CurrentRelPos : FormationOffset;
			SetActorLocation(PlayerJet->GetActorLocation() + BasePos + FVector(0.f, FMath::Sin(LifeTime * 34.f) * 16.f, FMath::Cos(LifeTime * 29.f) * 10.f));
		}
		LifeTime += ClampedDt;
		return;
	}

	LifeTime += ScaledDt;
	const FVector JetPos = PlayerJet->GetActorLocation();
	const float JetCruiseSpeed = FMath::Max(5000.0f, PlayerJet->CruiseSpeed);
	const bool bPortrait = IsPortraitGameViewport();
	const float LateralViewportScale = bPortrait ? 0.56f : 1.0f;
	FEnemyDogfightState& St = GEnemyStates.FindOrAdd(this);
	if (!St.bKinematicsInitialized)
	{
		St.CurrentRelPos = FormationOffset;
		St.TargetWaypoint = FormationOffset;
		St.bKinematicsInitialized = true;
	}

	// Dynamic enemy afterburner Mach-diamond flicker (scales slightly up when pulling G-loads!)
	const float AccelBoost = FMath::Clamp(St.SmoothedRelAcc.Size() / 1800.0f, 0.0f, 0.28f);
	const float FlamePulse = (0.94f + AccelBoost) + 0.08f * FMath::Sin(LifeTime * 56.0f + PhaseSeed);
	if (ThrusterConeLeft && ThrusterConeLeft->IsVisible())
	{
		const float BaseL = (EnemyKind == ETypeceptorEnemyKind::IncomingMissile) ? 0.55f : 0.78f;
		const float BaseR = (EnemyKind == ETypeceptorEnemyKind::IncomingMissile) ? 0.36f : 0.76f;
		ThrusterConeLeft->SetRelativeScale3D(FVector(BaseL * FlamePulse, BaseR, BaseR));
		if (ThrusterConeRight && ThrusterConeRight->IsVisible())
		{
			ThrusterConeRight->SetRelativeScale3D(FVector(BaseL * FlamePulse, BaseR, BaseR));
		}
	}

	if (EnemyKind == ETypeceptorEnemyKind::BossSubPart)
	{
		if (AssignedWord.Len() > 0 && !bMissileInbound && GetName().Contains(TEXT("MissileBay")))
		{
			AttackTimer += ScaledDt;
			if (AttackTimer >= 9.0f)
			{
				AttackTimer = 0.0f;
				GM->SpawnEnemyIncomingMissile(GetActorLocation() + FVector(0.f, 0.f, 120.f));
			}
		}
		return;
	}

	// 1. Over-the-Shoulder / Rear-Aspect Homing Missile (Roll-stabilized proportional navigation arc!)
	if (EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
	{
		ApproachProgress += ScaledDt / FMath::Max(1.5f, CloseDuration);
		const float T = FMath::Clamp(ApproachProgress, 0.0f, 1.0f);

		// Realistic LOAL launch loft & smooth proportional-navigation homing curve (no exaggerated corkscrew or drill spin)
		const float LoftArcZ = FMath::Sin(T * PI) * 240.0f * (1.0f - T * 0.45f);
		const float LeadArcY = FMath::Sin(T * PI) * FMath::Clamp(FormationOffset.Y * 0.16f, -220.0f, 220.0f);
		const float EaseClose = FMath::InterpEaseIn(0.0f, 1.0f, T, 1.35f);

		const FVector PlayerAimPos = JetPos + FVector(160.0f, 0.0f, 65.0f);
		const FVector StartRel = FormationOffset;
		const FVector CurrentWorld = FMath::Lerp(JetPos + StartRel, PlayerAimPos, EaseClose) + FVector(0.0f, LeadArcY, LoftArcZ);

		// Missile body points strictly along its true flight tangent toward the player
		FVector FlightTangent = (PlayerAimPos - CurrentWorld);
		if (FlightTangent.SizeSquared() < 16.0f)
		{
			FlightTangent = -FVector::ForwardVector;
		}
		FRotator MisRot = FlightTangent.GetSafeNormal().Rotation();
		St.MissileRollDeg += ScaledDt * 28.0f; // Gentle roll-stabilized fin trim, not a 540 deg/s drill!
		MisRot.Roll = St.MissileRollDeg;

		SetActorLocationAndRotation(CurrentWorld, MisRot);
		St.MissilePrevWorldPos = CurrentWorld;

		if (St.RedMissileTrail.IsValid() && FVector::DistSquared(CurrentWorld, St.LastTrailPos) >= FMath::Square(280.0f))
		{
			St.LastTrailPos = CurrentWorld;
			St.RedMissileTrail->PushSamplePoint(CurrentWorld);
		}

		if (ApproachProgress >= 1.0f && !bMissileInbound)
		{
			CleanupEnemyTrail(this);
			GM->HandleEnemyReachedPlayer(this, 10.0f);
		}
		return;
	}

	// 2. F-16C Fighting Falcon Close-In Scissors Dogfighter (Flies FORWARD in +X, closing via coordinated S-turns!)
	if (EnemyKind == ETypeceptorEnemyKind::SwarmDrone)
	{
		ApproachProgress += ScaledDt / FMath::Max(8.0f, CloseDuration);
		const float T = FMath::Clamp(ApproachProgress, 0.0f, 1.0f);

		// Periodically switches left/right scissors crossover lane while closing to medium gun range (never crowding cockpit!)
		const float ScissorsPeriod = 4.4f;
		const int32 ScissorsLeg = FMath::FloorToInt((LifeTime + PhaseSeed) / ScissorsPeriod);
		const float LegSign = (ScissorsLeg % 2 == 0) ? 1.0f : -1.0f;
		const float ScissorsWidth = FMath::Lerp(1250.0f, 580.0f, T) * LateralViewportScale;
		const float TargetX = FMath::Lerp(FMath::Max(8200.0f, FormationOffset.X), 2950.0f, T);
		const float TargetY = FMath::Clamp(FormationOffset.Y * (1.0f - T * 0.65f) + LegSign * ScissorsWidth, -2450.0f * LateralViewportScale, 2450.0f * LateralViewportScale);
		const float TargetZ = FMath::Lerp(FormationOffset.Z, 440.0f, T) + ((ScissorsLeg % 3 == 0) ? 145.0f : -75.0f);
		St.TargetWaypoint = FVector(TargetX, TargetY, TargetZ);

		const float Kp = 2.8f;
		const float Kd = 2.0f * FMath::Sqrt(Kp); // Critically damped: zero oscillation!
		const FVector RawAcc = ((St.TargetWaypoint - St.CurrentRelPos) * Kp - St.CurrentRelVel * Kd).GetClampedToMaxSize(2400.0f);

		St.SmoothedRelAcc = FMath::VInterpTo(St.SmoothedRelAcc, RawAcc, ScaledDt, 5.2f);
		St.CurrentRelVel += RawAcc * ScaledDt;
		St.CurrentRelPos += St.CurrentRelVel * ScaledDt;

		const FVector AirspeedVec(FMath::Max(4000.0f, JetCruiseSpeed + St.CurrentRelVel.X), St.CurrentRelVel.Y, St.CurrentRelVel.Z);
		const FQuat FighterQuat = SolveCoordinatedFighterOrientation(
			AirspeedVec, St.SmoothedRelAcc,
			/*MaxBankDeg*/ 64.0f, /*RollRate*/ 6.8f, /*TrimAoA*/ 2.2f, /*MaxExtraAoA*/ 7.5f,
			ScaledDt, St.SmoothedBankDeg, St.SmoothedAoADeg);

		SetActorLocationAndRotation(JetPos + St.CurrentRelPos, FighterQuat);

		if (ApproachProgress >= 1.0f && !bMissileInbound)
		{
			GM->HandleEnemyReachedPlayer(this, 8.0f);
		}
		return;
	}

	// 3. Tactical BFM State Planner for Mainline Fixed-Wing Aircraft:
	//    - Northrop B-2A Spirit (ArsenalBoss): Heavy flying-wing bomber, stately wide-radius shallow turns (<= 11 deg bank).
	//    - E-2D Hawkeye AWACS (EWJammer): Smooth racetrack orbit at steady altitude (<= 24 deg bank).
	//    - F-15EX Eagle II (HeavyGunship): Heavy twin-engine interceptor, sweeping coordinated turns (<= 46 deg bank).
	//    - F-22A Raptor / Su-57 Felon (LightInterceptor): Agile 5th-gen air-superiority fighter with reactive defensive break turns (<= 66 deg bank)!
	float SpringKp = 2.1f;
	float MaxAccel = 1950.0f;
	float MaxBankDeg = 64.0f;
	float RollResponse = 6.4f;
	float TrimAoA = 1.8f;
	float ExtraAoA = 7.2f;
	float HoldMinSec = 3.0f;
	float HoldMaxSec = 5.4f;
	float LateralSpan = 860.0f * LateralViewportScale;
	float VerticalSpan = 280.0f;
	float DepthSpan = 620.0f;

	if (EnemyKind == ETypeceptorEnemyKind::ArsenalBoss)
	{
		SpringKp = 0.42f;
		MaxAccel = 460.0f;
		MaxBankDeg = 11.0f;
		RollResponse = 2.2f;
		TrimAoA = 1.4f;
		ExtraAoA = 2.0f;
		HoldMinSec = 6.5f;
		HoldMaxSec = 9.5f;
		LateralSpan = 520.0f * LateralViewportScale;
		VerticalSpan = 95.0f;
		DepthSpan = 260.0f;
	}
	else if (EnemyKind == ETypeceptorEnemyKind::EWJammer)
	{
		SpringKp = 0.85f;
		MaxAccel = 860.0f;
		MaxBankDeg = 24.0f;
		RollResponse = 3.4f;
		TrimAoA = 2.0f;
		ExtraAoA = 3.2f;
		HoldMinSec = 4.8f;
		HoldMaxSec = 7.2f;
		LateralSpan = 840.0f * LateralViewportScale;
		VerticalSpan = 80.0f; // AWACS holds radar altitude level!
		DepthSpan = 340.0f;
	}
	else if (EnemyKind == ETypeceptorEnemyKind::HeavyGunship)
	{
		SpringKp = 1.35f;
		MaxAccel = 1550.0f;
		MaxBankDeg = 46.0f;
		RollResponse = 4.6f;
		TrimAoA = 2.0f;
		ExtraAoA = 5.8f;
		HoldMinSec = 3.8f;
		HoldMaxSec = 6.2f;
		LateralSpan = 740.0f * LateralViewportScale;
		VerticalSpan = 230.0f;
		DepthSpan = 460.0f;
	}

	const float SafeMaxAbsY = (bPortrait ? 2350.0f : 4050.0f);
	auto ClampToFrustumSafeBox = [&](const FVector& Candidate) -> FVector
	{
		return FVector(
			FMath::Clamp(Candidate.X, 6800.0f, 13200.0f),
			FMath::Clamp(Candidate.Y, -SafeMaxAbsY, SafeMaxAbsY),
			FMath::Clamp(Candidate.Z, 340.0f, 1850.0f));
	};

	// Reactive Defensive BFM Break Turn: when player radar/typing begins locking onto an agile fighter, pilot executes a crisp banked break!
	St.DefensiveBreakCooldown = FMath::Max(0.0f, St.DefensiveBreakCooldown - ScaledDt);
	const FString& InputBuf = GM->GetInputBuffer();
	const int32 CurMatched = (!InputBuf.IsEmpty() && AssignedWord.StartsWith(InputBuf, ESearchCase::IgnoreCase)) ? InputBuf.Len() : 0;
	if (EnemyKind == ETypeceptorEnemyKind::LightInterceptor
		&& CurMatched > St.LastSeenMatchedChars
		&& St.DefensiveBreakCooldown <= 0.0f
		&& !bMissileInbound)
	{
		St.DefensiveBreakCooldown = FMath::FRandRange(4.8f, 7.2f);
		St.ManeuverTimer = FMath::FRandRange(2.4f, 3.6f);
		// Break inward if near outer screen edge, otherwise break away from current side
		const float BreakSign = (FMath::Abs(St.CurrentRelPos.Y) > SafeMaxAbsY * 0.55f)
			? -FMath::Sign(St.CurrentRelPos.Y)
			: ((FMath::FRand() >= 0.5f) ? 1.0f : -1.0f);
		const FVector BreakTarget(
			FormationOffset.X + FMath::FRandRange(-420.0f, 520.0f),
			St.CurrentRelPos.Y + BreakSign * FMath::FRandRange(860.0f, 1320.0f) * LateralViewportScale,
			St.CurrentRelPos.Z + FMath::FRandRange(-165.0f, 260.0f));
		St.TargetWaypoint = ClampToFrustumSafeBox(BreakTarget);
	}
	St.LastSeenMatchedChars = CurMatched;

	// Scheduled BFM Maneuver Segments: Cruise Hold -> Coordinated Banked Cross-Turn -> Yo-Yo Altitude Shift -> Rejoin Slot
	St.ManeuverTimer -= ScaledDt;
	if (St.ManeuverTimer <= 0.0f)
	{
		St.ManeuverCycle = (St.ManeuverCycle + 1) % 4;
		St.ManeuverTimer = FMath::FRandRange(HoldMinSec, HoldMaxSec);

		FVector NextOffset = FormationOffset;
		switch (St.ManeuverCycle)
		{
		case 0:
			// Wingman steady cruise near home slot
			NextOffset += FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-110.f, 110.f) * LateralViewportScale, FMath::FRandRange(-35.f, 45.f));
			break;
		case 1:
			// Coordinated banked cross-turn to left flank + slight High Yo-Yo climb
			NextOffset += FVector(DepthSpan * 0.6f, -LateralSpan, VerticalSpan * 0.75f);
			break;
		case 2:
			// Sweeping coordinated turn across to right flank + shallow energy dive
			NextOffset += FVector(-DepthSpan * 0.5f, LateralSpan, -VerticalSpan * 0.55f);
			break;
		default:
			// High-cover perch before banking back to formation
			NextOffset += FVector(DepthSpan * 0.85f, LateralSpan * 0.25f * ((PhaseSeed > PI) ? 1.f : -1.f), VerticalSpan);
			break;
		}
		St.TargetWaypoint = ClampToFrustumSafeBox(NextOffset);
	}

	// Critically-damped spring-damper integration (Kd = 2*sqrt(Kp) guarantees smooth S-curves with ZERO overshoot or twitching!)
	const float SpringKd = 2.0f * FMath::Sqrt(SpringKp);
	// Gentle high-altitude atmospheric breathing (long ~9s period, very small amplitude so aircraft never looks frozen on rails)
	const FVector AirBreath(
		0.0f,
		FMath::Sin(LifeTime * 0.68f + PhaseSeed) * 28.0f,
		FMath::Cos(LifeTime * 0.54f + PhaseSeed) * 18.0f);

	const FVector DesiredAcc = ((St.TargetWaypoint + AirBreath - St.CurrentRelPos) * SpringKp - St.CurrentRelVel * SpringKd).GetClampedToMaxSize(MaxAccel);
	St.SmoothedRelAcc = FMath::VInterpTo(St.SmoothedRelAcc, DesiredAcc, ScaledDt, RollResponse);
	St.CurrentRelVel += DesiredAcc * ScaledDt;
	St.CurrentRelPos += St.CurrentRelVel * ScaledDt;

	const FVector TrueAirspeedVec(FMath::Max(4500.0f, JetCruiseSpeed + St.CurrentRelVel.X), St.CurrentRelVel.Y, St.CurrentRelVel.Z);
	const FQuat CoordinatedQuat = SolveCoordinatedFighterOrientation(
		TrueAirspeedVec,
		St.SmoothedRelAcc,
		MaxBankDeg,
		RollResponse,
		TrimAoA,
		ExtraAoA,
		ScaledDt,
		St.SmoothedBankDeg,
		St.SmoothedAoADeg);

	SetActorLocationAndRotation(JetPos + St.CurrentRelPos, CoordinatedQuat);

	// Waves 1-3 remain missile-free warm-up stages for elementary school learners!
	if (!bMissileInbound && SpawnWave >= 4.0f && (EnemyKind == ETypeceptorEnemyKind::LightInterceptor || EnemyKind == ETypeceptorEnemyKind::HeavyGunship || EnemyKind == ETypeceptorEnemyKind::ArsenalBoss))
	{
		AttackTimer += ScaledDt;
		if (AttackTimer >= AttackCooldown)
		{
			AttackTimer = 0.0f;
			FVector MuzzleLoc = GetActorLocation() + FVector(-250.0f, 0.0f, -40.0f);
			if (EnemyMesh && EnemyMesh->DoesSocketExist(TEXT("SOCKET_Missile_R")))
			{
				MuzzleLoc = EnemyMesh->GetSocketLocation(TEXT("SOCKET_Missile_R"));
			}
			GM->SpawnEnemyIncomingMissile(MuzzleLoc);
		}
	}
}

bool ATypeceptorEnemy::ReceiveMissileImpact(const FVector& ImpactPoint)
{
	ATypeceptorGameMode* GM = OwnerGameMode.Get();
	RemainingStages--;

	if (RemainingStages > 0)
	{
		bMissileInbound = false;
		if (ShieldMesh)
		{
			ShieldMesh->SetVisibility(false);
		}
		if (GM)
		{
			GM->AssignNextStageWord(this);
		}
		return false;
	}

	if (EnemyKind == ETypeceptorEnemyKind::BossSubPart && ParentBoss.IsValid())
	{
		ATypeceptorEnemy* Boss = ParentBoss.Get();
		Boss->AliveSubPartCount = FMath::Max(0, Boss->AliveSubPartCount - 1);
		if (Boss->AliveSubPartCount == 0 && Boss->bCoreProtectedByParts)
		{
			Boss->bCoreProtectedByParts = false;
			if (GM)
			{
				GM->AssignNextStageWord(Boss);
			}
		}
	}

	CleanupEnemyTrail(this);
	if (GM)
	{
		GM->NotifyEnemyDestroyed(this, ImpactPoint);
	}
	Destroy();
	return true;
}

void ATypeceptorEnemy::TrimLastLetter()
{
	if (!bMissileInbound && !bCoreProtectedByParts && AssignedWord.Len() > 2)
	{
		AssignedWord = AssignedWord.LeftChop(1);
	}
}

void ATypeceptorEnemy::ApplyEmpStun(float DurationSeconds)
{
	EmpStunRemaining = FMath::Max(EmpStunRemaining, DurationSeconds);
}

FVector ATypeceptorEnemy::GetHudWorldAnchor() const
{
	if (EnemyMesh && EnemyMesh->DoesSocketExist(TEXT("SOCKET_HUD_Anchor")))
	{
		return EnemyMesh->GetSocketLocation(TEXT("SOCKET_HUD_Anchor"));
	}
	if (EnemyMesh && EnemyMesh->DoesSocketExist(TEXT("SOCKET_BossCore")))
	{
		return EnemyMesh->GetSocketLocation(TEXT("SOCKET_BossCore")) + FVector(0.0f, 0.0f, 260.0f);
	}
	return GetActorLocation() + FVector(0.0f, 0.0f, (EnemyKind == ETypeceptorEnemyKind::IncomingMissile) ? 90.0f : 220.0f);
}

float ATypeceptorEnemy::GetThreatUrgency() const
{
	if (EnemyKind == ETypeceptorEnemyKind::IncomingMissile || EnemyKind == ETypeceptorEnemyKind::SwarmDrone)
	{
		return FMath::Clamp(ApproachProgress, 0.0f, 1.0f);
	}
	if (AttackCooldown > 0.1f)
	{
		return FMath::Clamp(AttackTimer / AttackCooldown, 0.0f, 1.0f);
	}
	return 0.0f;
}
