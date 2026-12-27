#include "TypeceptorEnemy.h"
#include "TypeceptorAssets.h"
#include "TypeceptorGameMode.h"
#include "TypeceptorJetPawn.h"
#include "TypeceptorMissile.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/**
	 * External per-enemy dogfight agility & contrail state (preserves 100% binary UCLASS layout for Live Coding!).
	 */
	struct FEnemyDogfightState
	{
		FVector PrevLocalOffset = FVector::ZeroVector;
		FVector EntryStartOffset = FVector::ZeroVector;
		float EntryProgress = 1.0f;
		bool bHasPrevOffset = false;
		float JinkCooldown = 5.0f;
		float JinkRollAlpha = -1.0f;
		float JinkDir = 1.0f;
		FVector LastTrailPos = FVector::ZeroVector;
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
	St.JinkCooldown = FMath::FRandRange(3.5f, 7.5f);
	St.JinkDir = (FMath::FRand() >= 0.5f) ? 1.0f : -1.0f;

	// Dramatic cinematic squadron entrance: scream past player's wingtips from behind OR dive down out of high clouds!
	if (InKind == ETypeceptorEnemyKind::LightInterceptor || InKind == ETypeceptorEnemyKind::HeavyGunship || InKind == ETypeceptorEnemyKind::EWJammer)
	{
		St.EntryProgress = 0.0f;
		const float SideSign = (InFormationOffset.Y >= 0.0f) ? 1.0f : -1.0f;
		if (FMath::FRand() < 0.55f)
		{
			// High-speed wingtip overtake fly-in from behind camera!
			St.EntryStartOffset = FVector(-2200.0f, SideSign * FMath::FRandRange(1350.0f, 2250.0f), FMath::FRandRange(220.0f, 780.0f));
		}
		else
		{
			// Steep dive down from upper cloud deck ahead!
			St.EntryStartOffset = InFormationOffset + FVector(5200.0f, SideSign * 1650.0f, 2800.0f);
		}
	}
	else
	{
		St.EntryProgress = 1.0f;
		St.EntryStartOffset = InFormationOffset;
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
			SetActorLocation(PlayerJet->GetActorLocation() + FormationOffset + FVector(0.f, FMath::Sin(LifeTime * 48.f) * 24.f, FMath::Cos(LifeTime * 39.f) * 14.f));
		}
		LifeTime += ClampedDt;
		return;
	}

	LifeTime += ScaledDt;
	const FVector JetPos = PlayerJet->GetActorLocation();
	FEnemyDogfightState& St = GEnemyStates.FindOrAdd(this);

	// Dynamic enemy afterburner Mach-diamond flicker
	const float FlamePulse = 0.94f + 0.14f * FMath::Sin(LifeTime * 56.0f + PhaseSeed);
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

	if (EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
	{
		ApproachProgress += ScaledDt / FMath::Max(1.5f, CloseDuration);
		const float T = FMath::Clamp(ApproachProgress, 0.0f, 1.0f);
		const float CorkscrewFade = 1.0f - T * 0.75f;
		const FVector SpiralWeave(
			0.0f,
			FMath::Cos(LifeTime * 3.8f + PhaseSeed) * 190.0f * CorkscrewFade,
			FMath::Sin(LifeTime * 3.8f + PhaseSeed) * 115.0f * CorkscrewFade);

		const FVector CurrentWorld = FMath::Lerp(JetPos + FormationOffset, JetPos + FVector(120.0f, 0.0f, 35.0f), T) + SpiralWeave;
		const FVector DirToJet = (JetPos - CurrentWorld).GetSafeNormal();
		FRotator MisRot = DirToJet.Rotation();
		MisRot.Roll = LifeTime * 540.0f;
		SetActorLocationAndRotation(CurrentWorld, MisRot);

		if (St.RedMissileTrail.IsValid() && FVector::DistSquared(CurrentWorld, St.LastTrailPos) >= FMath::Square(320.0f))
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

	if (EnemyKind == ETypeceptorEnemyKind::SwarmDrone)
	{
		ApproachProgress += ScaledDt / FMath::Max(8.0f, CloseDuration);
		const float T = FMath::Clamp(ApproachProgress, 0.0f, 1.0f);
		const float SwirlY = FMath::Sin(LifeTime * 2.35f + PhaseSeed) * 440.0f * (1.0f - T * 0.55f);
		const float SwirlZ = FMath::Cos(LifeTime * 1.85f + PhaseSeed) * 210.0f * (1.0f - T * 0.55f);
		const FVector TargetWorld = FMath::Lerp(JetPos + FormationOffset, JetPos + FVector(260.0f, 0.0f, 50.0f), T)
			+ FVector(0.0f, SwirlY, SwirlZ);

		const FVector MoveDir = (JetPos - TargetWorld).GetSafeNormal();
		FRotator DroneRot = MoveDir.Rotation();
		DroneRot.Roll = FMath::Cos(LifeTime * 2.35f + PhaseSeed) * 48.0f;
		SetActorLocationAndRotation(TargetWorld, DroneRot);

		if (ApproachProgress >= 1.0f && !bMissileInbound)
		{
			GM->HandleEnemyReachedPlayer(this, 8.0f);
		}
		return;
	}

	// Thrilling High-G Dogfight Figure-8 & Banking Weaves!
	// Keeps aircraft well inside the forward camera frustum while giving dramatic roll, pitch & evasive snap-rolls!
	float AmpY = 580.0f;
	float AmpZ = 215.0f;
	float AmpX = 320.0f;
	float Freq = 1.05f;
	float MaxBankDeg = 48.0f;

	if (EnemyKind == ETypeceptorEnemyKind::ArsenalBoss)
	{
		AmpY = 310.0f;
		AmpZ = 110.0f;
		AmpX = 160.0f;
		Freq = 0.36f;
		MaxBankDeg = 12.0f;
	}
	else if (EnemyKind == ETypeceptorEnemyKind::HeavyGunship)
	{
		AmpY = 440.0f;
		AmpZ = 165.0f;
		AmpX = 240.0f;
		Freq = 0.72f;
		MaxBankDeg = 32.0f;
	}
	else if (EnemyKind == ETypeceptorEnemyKind::EWJammer)
	{
		AmpY = 520.0f;
		AmpZ = 185.0f;
		AmpX = 260.0f;
		Freq = 0.88f;
		MaxBankDeg = 38.0f;
	}

	const float TPhase = LifeTime * Freq + PhaseSeed;
	const float OffsetY = FMath::Sin(TPhase) * AmpY + FMath::Sin(TPhase * 2.1f) * (AmpY * 0.22f);
	const float OffsetZ = FMath::Sin(TPhase * 1.65f + 0.7f) * AmpZ;
	const float OffsetX = FMath::Cos(TPhase * 0.85f) * AmpX;
	const FVector LocalOffset(OffsetX, OffsetY, OffsetZ);

	FVector LocalVel = FVector::ZeroVector;
	if (St.bHasPrevOffset && ScaledDt > 0.0005f)
	{
		LocalVel = (LocalOffset - St.PrevLocalOffset) / ScaledDt;
	}
	St.PrevLocalOffset = LocalOffset;
	St.bHasPrevOffset = true;

	float BankRoll = FMath::Clamp(LocalVel.Y * 0.072f, -MaxBankDeg, MaxBankDeg);
	const float PitchAngle = FMath::Clamp(LocalVel.Z * 0.036f, -15.0f, 16.0f);
	const float YawAngle = FMath::Clamp(LocalVel.Y * 0.018f, -13.0f, 13.0f);

	// Periodic tactical 360-degree evasive aileron jink on agile LightInterceptors!
	if (EnemyKind == ETypeceptorEnemyKind::LightInterceptor)
	{
		if (St.JinkRollAlpha >= 0.0f)
		{
			St.JinkRollAlpha += ScaledDt * 2.15f;
			if (St.JinkRollAlpha >= 1.0f)
			{
				St.JinkRollAlpha = -1.0f;
				St.JinkCooldown = FMath::FRandRange(4.8f, 8.2f);
				St.JinkDir = -St.JinkDir;
			}
			else
			{
				BankRoll += FMath::InterpEaseInOut(0.0f, 1.0f, St.JinkRollAlpha, 2.0f) * 360.0f * St.JinkDir;
			}
		}
		else
		{
			St.JinkCooldown -= ScaledDt;
			if (St.JinkCooldown <= 0.0f)
			{
				St.JinkRollAlpha = 0.0f;
			}
		}
	}

	// Smooth cinematic squadron fly-in interpolation into combat formation!
	FVector ActiveFormation = FormationOffset;
	if (St.EntryProgress < 1.0f)
	{
		St.EntryProgress = FMath::Min(1.0f, St.EntryProgress + ScaledDt * 1.15f);
		const float EaseT = FMath::InterpEaseOut(0.0f, 1.0f, St.EntryProgress, 2.4f);
		ActiveFormation = FMath::Lerp(St.EntryStartOffset, FormationOffset, EaseT);
	}

	const FVector DesiredPos = JetPos + ActiveFormation + LocalOffset;
	SetActorLocationAndRotation(DesiredPos, FRotator(PitchAngle, YawAngle, BankRoll));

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
