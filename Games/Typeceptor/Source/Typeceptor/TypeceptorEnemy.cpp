#include "TypeceptorEnemy.h"
#include "TypeceptorGameMode.h"
#include "TypeceptorJetPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

ATypeceptorEnemy::ATypeceptorEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	RootPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RootPivot"));
	SetRootComponent(RootPivot);

	EnemyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EnemyMesh"));
	EnemyMesh->SetupAttachment(RootPivot);
	EnemyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldMesh"));
	ShieldMesh->SetupAttachment(EnemyMesh);
	ShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldMesh->SetCastShadow(false);
	ShieldMesh->SetVisibility(false);

	ThrusterConeLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThrusterConeLeft"));
	ThrusterConeLeft->SetupAttachment(EnemyMesh);
	ThrusterConeLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThrusterConeLeft->SetCastShadow(false);
	ThrusterConeLeft->SetVisibility(false);

	ThrusterConeRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThrusterConeRight"));
	ThrusterConeRight->SetupAttachment(EnemyMesh);
	ThrusterConeRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThrusterConeRight->SetCastShadow(false);
	ThrusterConeRight->SetVisibility(false);
}

void ATypeceptorEnemy::BeginPlay()
{
	Super::BeginPlay();
	PhaseSeed = FMath::FRandRange(0.0f, 6.28318f);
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

	const TCHAR* MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_Enemy_Interceptor.SM_Enemy_Interceptor");
	RemainingStages = 1;

	switch (EnemyKind)
	{
	case ETypeceptorEnemyKind::SwarmDrone:
		MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_Enemy_SwarmDrone.SM_Enemy_SwarmDrone");
		EnemyMesh->SetRelativeScale3D(FVector(2.05f));
		// Kid-friendly gentle approach duration (26s in early waves, never faster than 14s!)
		CloseDuration = FMath::Max(14.0f, 28.0f - InWaveNumber * 0.9f);
		break;

	case ETypeceptorEnemyKind::LightInterceptor:
		MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_Enemy_Interceptor.SM_Enemy_Interceptor");
		EnemyMesh->SetRelativeScale3D(FVector(1.50f));
		// Calm missile fire interval for elementary school pacing (starts shooting only from Wave 4+!)
		AttackCooldown = FMath::Max(11.0f, 20.0f - InWaveNumber * 0.65f);
		AttackTimer = FMath::FRandRange(0.0f, AttackCooldown * 0.35f);
		break;

	case ETypeceptorEnemyKind::IncomingMissile:
		MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_Missile_FoxTwo.SM_Missile_FoxTwo");
		EnemyMesh->SetRelativeScale3D(FVector(2.00f));
		// Plenty of time (11~14 seconds) for a 3rd-grader to spot, read, and type the 3-letter word!
		CloseDuration = FMath::Max(9.5f, 14.5f - InWaveNumber * 0.30f);
		break;

	case ETypeceptorEnemyKind::HeavyGunship:
		MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_Enemy_HeavyGunship.SM_Enemy_HeavyGunship");
		EnemyMesh->SetRelativeScale3D(FVector(1.50f));
		RemainingStages = 2;
		AttackCooldown = FMath::Max(12.5f, 19.0f - InWaveNumber * 0.50f);
		AttackTimer = AttackCooldown * 0.30f;
		break;

	case ETypeceptorEnemyKind::EWJammer:
		MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_Enemy_EWJammer.SM_Enemy_EWJammer");
		EnemyMesh->SetRelativeScale3D(FVector(1.58f));
		AttackCooldown = 14.0f;
		break;

	case ETypeceptorEnemyKind::ArsenalBoss:
		MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_Boss_ArsenalHull.SM_Boss_ArsenalHull");
		EnemyMesh->SetRelativeScale3D(FVector(1.25f));
		RemainingStages = 2;
		bCoreProtectedByParts = true;
		AttackCooldown = 15.0f;
		break;

	case ETypeceptorEnemyKind::BossSubPart:
		EnemyMesh->SetRelativeScale3D(FVector(1.05f));
		if (InAttachSocket.ToString().Contains(TEXT("Radar")))
		{
			MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_BossPart_RadarTower.SM_BossPart_RadarTower");
		}
		else if (InAttachSocket.ToString().Contains(TEXT("MissileBay")))
		{
			MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_BossPart_MissileBay.SM_BossPart_MissileBay");
		}
		else
		{
			MeshPath = TEXT("/Game/Typeceptor/Meshes/SM_BossPart_EnginePod.SM_BossPart_EnginePod");
		}
		break;
	}

	if (UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, MeshPath))
	{
		EnemyMesh->SetStaticMesh(LoadedMesh);
	}

	// Override incoming missile glow band to Crimson Red so player clearly distinguishes enemy missiles!
	if (EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
	{
		if (UMaterialInterface* RedMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Red.M_Emissive_Red")))
		{
			if (EnemyMesh->GetNumMaterials() >= 4)
			{
				EnemyMesh->SetMaterial(3, RedMat);
			}
		}
	}

	// Attach glowing thruster cones
	if (UStaticMesh* AbMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_AfterburnerCone.SM_VFX_AfterburnerCone")))
	{
		UMaterialInterface* RedFlame = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_AfterburnerRed.M_VFX_AfterburnerRed"));
		if (!RedFlame)
		{
			RedFlame = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Red.M_Emissive_Red"));
		}

		if (EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
		{
			ThrusterConeLeft->SetStaticMesh(AbMesh);
			ThrusterConeLeft->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Trail"));
			ThrusterConeLeft->SetRelativeScale3D(FVector(0.55f, 0.35f, 0.35f));
			if (RedFlame) ThrusterConeLeft->SetMaterial(0, RedFlame);
			ThrusterConeLeft->SetVisibility(true);
		}
		else if (EnemyKind == ETypeceptorEnemyKind::SwarmDrone || (EnemyKind == ETypeceptorEnemyKind::BossSubPart && EnemyMesh->DoesSocketExist(TEXT("SOCKET_Afterburner"))))
		{
			ThrusterConeLeft->SetStaticMesh(AbMesh);
			ThrusterConeLeft->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Afterburner"));
			ThrusterConeLeft->SetRelativeScale3D(FVector(0.65f, 0.65f, 0.65f));
			if (RedFlame) ThrusterConeLeft->SetMaterial(0, RedFlame);
			ThrusterConeLeft->SetVisibility(true);
		}
		else if (EnemyMesh->DoesSocketExist(TEXT("SOCKET_Afterburner_L")))
		{
			ThrusterConeLeft->SetStaticMesh(AbMesh);
			ThrusterConeLeft->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Afterburner_L"));
			ThrusterConeLeft->SetRelativeScale3D(FVector(0.85f, 0.85f, 0.85f));
			ThrusterConeRight->SetStaticMesh(AbMesh);
			ThrusterConeRight->AttachToComponent(EnemyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("SOCKET_Afterburner_R"));
			ThrusterConeRight->SetRelativeScale3D(FVector(0.85f, 0.85f, 0.85f));
			if (RedFlame)
			{
				ThrusterConeLeft->SetMaterial(0, RedFlame);
				ThrusterConeRight->SetMaterial(0, RedFlame);
			}
			ThrusterConeLeft->SetVisibility(true);
			ThrusterConeRight->SetVisibility(true);
		}
	}

	// Setup Heavy Gunship / Boss Hex Shield Sphere
	if (EnemyKind == ETypeceptorEnemyKind::HeavyGunship)
	{
		if (UStaticMesh* ShMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_ShieldHexSphere.SM_VFX_ShieldHexSphere")))
		{
			ShieldMesh->SetStaticMesh(ShMesh);
			ShieldMesh->SetRelativeScale3D(FVector(12.5f, 10.5f, 4.2f));
			if (UMaterialInterface* ShMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_ShieldAmber.M_VFX_ShieldAmber")))
			{
				ShieldMesh->SetMaterial(0, ShMat);
			}
			ShieldMesh->SetVisibility(true);
		}
	}

	// Attach BossSubPart directly onto ArsenalBoss socket!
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

	const float TimeScale = GM->GetEnemyTimeScale();
	const float ScaledDt = DeltaTime * TimeScale;

	if (EmpStunRemaining > 0.0f)
	{
		EmpStunRemaining -= DeltaTime;
		// Stay locked in airspace formation while stunned, slight electric jitter
		if (EnemyKind != ETypeceptorEnemyKind::BossSubPart)
		{
			SetActorLocation(PlayerJet->GetActorLocation() + FormationOffset + FVector(0.f, FMath::Sin(LifeTime * 45.f) * 18.f, 0.f));
		}
		LifeTime += DeltaTime;
		return;
	}

	LifeTime += ScaledDt;
	const FVector JetPos = PlayerJet->GetActorLocation();

	if (EnemyKind == ETypeceptorEnemyKind::BossSubPart)
	{
		// Sub-parts ride directly on Boss parent sockets; check missile bay periodic fire
		if (AssignedWord.Len() > 0 && !bMissileInbound && GetName().Contains(TEXT("MissileBay")))
		{
			AttackTimer += ScaledDt;
			if (AttackTimer >= 8.5f)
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
		const FVector CurrentWorld = FMath::Lerp(JetPos + FormationOffset, JetPos + FVector(120.0f, 0.0f, 35.0f), FMath::Clamp(ApproachProgress, 0.0f, 1.0f));
		const FVector DirToJet = (JetPos - CurrentWorld).GetSafeNormal();
		SetActorLocationAndRotation(CurrentWorld, DirToJet.Rotation());

		if (ApproachProgress >= 1.0f && !bMissileInbound)
		{
			GM->HandleEnemyReachedPlayer(this, 10.0f);
		}
		return;
	}

	if (EnemyKind == ETypeceptorEnemyKind::SwarmDrone)
	{
		ApproachProgress += ScaledDt / FMath::Max(8.0f, CloseDuration);
		const float SwirlY = FMath::Sin(LifeTime * 1.4f + PhaseSeed) * 220.0f * (1.0f - ApproachProgress * 0.6f);
		const float SwirlZ = FMath::Cos(LifeTime * 1.1f + PhaseSeed) * 110.0f * (1.0f - ApproachProgress * 0.6f);
		const FVector TargetWorld = FMath::Lerp(JetPos + FormationOffset, JetPos + FVector(260.0f, 0.0f, 50.0f), FMath::Clamp(ApproachProgress, 0.0f, 1.0f))
			+ FVector(0.0f, SwirlY, SwirlZ);

		const FVector MoveDir = (JetPos - TargetWorld).GetSafeNormal();
		FRotator DroneRot = MoveDir.Rotation();
		DroneRot.Roll = FMath::Cos(LifeTime * 1.4f + PhaseSeed) * 18.0f;
		SetActorLocationAndRotation(TargetWorld, DroneRot);

		if (ApproachProgress >= 1.0f && !bMissileInbound)
		{
			GM->HandleEnemyReachedPlayer(this, 8.0f);
		}
		return;
	}

	// Dogfight formation aircraft fly calmly ahead along +X with gentle motion so young learners can read words comfortably!
	const float AmpY = (EnemyKind == ETypeceptorEnemyKind::ArsenalBoss) ? 180.0f : (EnemyKind == ETypeceptorEnemyKind::HeavyGunship ? 150.0f : 210.0f);
	const float AmpZ = (EnemyKind == ETypeceptorEnemyKind::ArsenalBoss) ? 65.0f : 80.0f;
	const float Freq = (EnemyKind == ETypeceptorEnemyKind::ArsenalBoss) ? 0.28f : (EnemyKind == ETypeceptorEnemyKind::HeavyGunship ? 0.40f : 0.55f);

	const float OffsetY = FMath::Sin(LifeTime * Freq + PhaseSeed) * AmpY;
	const float OffsetZ = FMath::Cos(LifeTime * Freq * 0.8f + PhaseSeed) * AmpZ;
	const float OffsetX = FMath::Sin(LifeTime * Freq * 0.5f + PhaseSeed) * 110.0f;

	const FVector DesiredPos = JetPos + FormationOffset + FVector(OffsetX, OffsetY, OffsetZ);
	const float BankRoll = FMath::Cos(LifeTime * Freq + PhaseSeed) * ((EnemyKind == ETypeceptorEnemyKind::ArsenalBoss) ? 6.0f : 15.0f);
	const float PitchAngle = -FMath::Sin(LifeTime * Freq * 0.8f + PhaseSeed) * 3.5f;
	SetActorLocationAndRotation(DesiredPos, FRotator(PitchAngle, 0.0f, BankRoll));

	// Waves 1-3 are completely missile-free warm-up stages! Enemy missiles only start gently from Wave 4+!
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
		// Shield / Stage broken, refresh next stage word immediately!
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

	// Notify parent ArsenalBoss if a modular hardpoint was destroyed!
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
