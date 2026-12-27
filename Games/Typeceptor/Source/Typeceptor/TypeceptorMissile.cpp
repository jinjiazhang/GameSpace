#include "TypeceptorMissile.h"
#include "TypeceptorEnemy.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"

// ==============================================================================
// ATypeceptorExplosionFX
// ==============================================================================
ATypeceptorExplosionFX::ATypeceptorExplosionFX()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	FireballCore = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FireballCore"));
	FireballCore->SetupAttachment(Root);
	FireballCore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FireballCore->SetCastShadow(false);

	ShockwaveCone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShockwaveCone"));
	ShockwaveCone->SetupAttachment(Root);
	ShockwaveCone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShockwaveCone->SetCastShadow(false);

	BlastFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BlastFlashLight"));
	BlastFlashLight->SetupAttachment(Root);
	BlastFlashLight->SetLightColor(FLinearColor(1.0f, 0.52f, 0.12f));
	BlastFlashLight->SetIntensity(160000.0f);
	BlastFlashLight->SetAttenuationRadius(4500.0f);
	BlastFlashLight->SetCastShadows(false);

	for (int32 i = 0; i < 10; ++i)
	{
		UStaticMeshComponent* Shard = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DebrisShard_%d"), i));
		Shard->SetupAttachment(Root);
		Shard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shard->SetCastShadow(false);
		DebrisShards.Add(Shard);
	}
}

void ATypeceptorExplosionFX::InitializeExplosion(float InScaleMultiplier, const FLinearColor& InColor)
{
	ScaleMul = InScaleMultiplier;
	BlastFlashLight->SetLightColor(InColor);
	BlastFlashLight->SetIntensity(180000.0f * ScaleMul);

	if (UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_ShieldHexSphere.SM_VFX_ShieldHexSphere")))
	{
		FireballCore->SetStaticMesh(SphereMesh);
		if (UMaterialInterface* FireMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_ExplosionCore.M_VFX_ExplosionCore")))
		{
			FireballCore->SetMaterial(0, FireMat);
		}
		else if (UMaterialInterface* RedEm = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Red.M_Emissive_Red")))
		{
			FireballCore->SetMaterial(0, RedEm);
		}
	}

	if (UStaticMesh* ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_SonicBoomCone.SM_VFX_SonicBoomCone")))
	{
		ShockwaveCone->SetStaticMesh(ConeMesh);
		if (UMaterialInterface* SwMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_Shockwave.M_VFX_Shockwave")))
		{
			ShockwaveCone->SetMaterial(0, SwMat);
		}
	}

	UStaticMesh* DebA = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_DebrisChunk_A.SM_VFX_DebrisChunk_A"));
	UStaticMesh* DebB = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_DebrisChunk_B.SM_VFX_DebrisChunk_B"));

	DebrisVelocities.Reset();
	DebrisSpins.Reset();
	for (int32 i = 0; i < DebrisShards.Num(); ++i)
	{
		UStaticMesh* Chosen = (i % 2 == 0 || !DebB) ? DebA : DebB;
		if (Chosen)
		{
			DebrisShards[i]->SetStaticMesh(Chosen);
			DebrisShards[i]->SetRelativeScale3D(FVector(FMath::FRandRange(1.2f, 2.4f) * ScaleMul));
		}
		const FVector RandDir = FMath::VRand();
		DebrisVelocities.Add(RandDir * FMath::FRandRange(900.0f, 2800.0f) * ScaleMul + FVector(3800.0f, 0.0f, 350.0f));
		DebrisSpins.Add(FRotator(FMath::FRandRange(-520.f, 520.f), FMath::FRandRange(-520.f, 520.f), FMath::FRandRange(-520.f, 520.f)));
	}

	if (UNiagaraSystem* NiagaraBurst = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Typeceptor/VFX/NS_AirburstExplosion.NS_AirburstExplosion")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), NiagaraBurst, GetActorLocation(), FRotator::ZeroRotator, FVector(ScaleMul));
	}

	if (USoundWave* BoomSfx = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_ExplosionAirburst.SFX_ExplosionAirburst")))
	{
		// Keep explosion volume moderate so English word pronunciation remains crystal clear!
		UGameplayStatics::PlaySound2D(this, BoomSfx, FMath::Clamp(0.46f * ScaleMul, 0.35f, 0.65f), FMath::FRandRange(0.94f, 1.08f));
	}
}

void ATypeceptorExplosionFX::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Age += DeltaTime;
	const float T = FMath::Clamp(Age / MaxDuration, 0.0f, 1.0f);

	// Fast plasma expansion -> collapse
	const float CoreRadius = (T < 0.22f)
		? FMath::Lerp(0.4f, 4.6f, T / 0.22f)
		: FMath::Lerp(4.6f, 0.05f, (T - 0.22f) / 0.78f);
	FireballCore->SetRelativeScale3D(FVector(CoreRadius * ScaleMul));
	FireballCore->SetVisibility(T < 0.65f);

	// Rapidly expanding supersonic shockwave cone
	const float SwRadius = FMath::Lerp(0.3f, 3.2f, FMath::Sqrt(T)) * ScaleMul;
	ShockwaveCone->SetRelativeScale3D(FVector(SwRadius * 0.35f, SwRadius, SwRadius));
	ShockwaveCone->SetVisibility(T < 0.38f);

	BlastFlashLight->SetIntensity(180000.0f * ScaleMul * FMath::Pow(1.0f - T, 3.0f));

	for (int32 i = 0; i < DebrisShards.Num(); ++i)
	{
		if (DebrisVelocities.IsValidIndex(i))
		{
			DebrisVelocities[i].Z -= 1400.0f * DeltaTime;
			DebrisShards[i]->AddWorldOffset(DebrisVelocities[i] * DeltaTime);
			DebrisShards[i]->AddLocalRotation(DebrisSpins[i] * DeltaTime);
			DebrisShards[i]->SetRelativeScale3D(DebrisShards[i]->GetRelativeScale3D() * (1.0f - DeltaTime * 0.65f));
		}
	}

	if (Age >= MaxDuration)
	{
		Destroy();
	}
}

// ==============================================================================
// ATypeceptorFlareFX
// ==============================================================================
ATypeceptorFlareFX::ATypeceptorFlareFX()
{
	PrimaryActorTick.bCanEverTick = true;

	FlareCore = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlareCore"));
	SetRootComponent(FlareCore);
	FlareCore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlareCore->SetCastShadow(false);

	FlareLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlareLight"));
	FlareLight->SetupAttachment(FlareCore);
	FlareLight->SetLightColor(FLinearColor(1.0f, 0.78f, 0.22f));
	FlareLight->SetIntensity(42000.0f);
	FlareLight->SetAttenuationRadius(1800.0f);
	FlareLight->SetCastShadows(false);
}

void ATypeceptorFlareFX::InitializeFlare(const FVector& InVelocity)
{
	Velocity = InVelocity;
	if (UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_ShieldHexSphere.SM_VFX_ShieldHexSphere")))
	{
		FlareCore->SetStaticMesh(SphereMesh);
		FlareCore->SetRelativeScale3D(FVector(0.36f));
		if (UMaterialInterface* AmberMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_Emissive_Amber.M_Emissive_Amber")))
		{
			FlareCore->SetMaterial(0, AmberMat);
		}
		else if (UMaterialInterface* RedMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Red.M_Emissive_Red")))
		{
			FlareCore->SetMaterial(0, RedMat);
		}
	}
}

void ATypeceptorFlareFX::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Age += DeltaTime;
	Velocity.Z -= 1250.0f * DeltaTime;
	AddActorWorldOffset(Velocity * DeltaTime);
	const float Fade = FMath::Clamp(1.0f - Age / 1.6f, 0.0f, 1.0f);
	FlareCore->SetRelativeScale3D(FVector(0.36f * Fade));
	FlareLight->SetIntensity(42000.0f * Fade);
	if (Age >= 1.6f)
	{
		Destroy();
	}
}

// ==============================================================================
// ATypeceptorSmokeTrailFX (24-Segment 3D Curving Missile Smoke Ribbon!)
// ==============================================================================
ATypeceptorSmokeTrailFX::ATypeceptorSmokeTrailFX()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	for (int32 i = 0; i < 24; ++i)
	{
		UStaticMeshComponent* Seg = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("SmokeSeg_%d"), i));
		Seg->SetupAttachment(Root);
		Seg->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Seg->SetCastShadow(false);
		Seg->SetVisibility(false);
		RibbonSegments.Add(Seg);
	}
}

void ATypeceptorSmokeTrailFX::InitializeTrail(bool bEnemyRedTint)
{
	UStaticMesh* ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_AfterburnerCone.SM_VFX_AfterburnerCone"));
	UMaterialInterface* SmokeMat = LoadObject<UMaterialInterface>(nullptr,
		bEnemyRedTint
		? TEXT("/Game/Typeceptor/Materials/M_VFX_AfterburnerRed.M_VFX_AfterburnerRed")
		: TEXT("/Game/Typeceptor/Materials/M_VFX_Shockwave.M_VFX_Shockwave"));

	for (UStaticMeshComponent* Seg : RibbonSegments)
	{
		if (ConeMesh) Seg->SetStaticMesh(ConeMesh);
		if (SmokeMat) Seg->SetMaterial(0, SmokeMat);
	}

	KnotPoints.Reset();
	KnotAges.Reset();
	KnotPoints.Add(GetActorLocation());
	KnotAges.Add(0.0f);
}

void ATypeceptorSmokeTrailFX::PushSamplePoint(const FVector& NewPoint)
{
	if (KnotPoints.Num() >= RibbonSegments.Num() + 1)
	{
		KnotPoints.RemoveAt(0);
		KnotAges.RemoveAt(0);
	}
	KnotPoints.Add(NewPoint);
	KnotAges.Add(0.0f);
}

void ATypeceptorSmokeTrailFX::DetachAndFade()
{
	bDetached = true;
}

void ATypeceptorSmokeTrailFX::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	for (float& A : KnotAges)
	{
		A += DeltaTime;
	}

	if (bDetached)
	{
		DetachedTime += DeltaTime;
		if (DetachedTime >= 1.15f)
		{
			Destroy();
			return;
		}
	}

	const int32 NumSegs = FMath::Min(RibbonSegments.Num(), KnotPoints.Num() - 1);
	for (int32 i = 0; i < RibbonSegments.Num(); ++i)
	{
		UStaticMeshComponent* Seg = RibbonSegments[i];
		if (i >= NumSegs)
		{
			Seg->SetVisibility(false);
			continue;
		}

		const FVector P0 = KnotPoints[i];
		const FVector P1 = KnotPoints[i + 1];
		const FVector Delta = P1 - P0;
		const float Len = Delta.Size();
		const float SegAge = KnotAges[i];

		if (Len < 10.0f || SegAge > 1.15f)
		{
			Seg->SetVisibility(false);
			continue;
		}

		// SM_VFX_AfterburnerCone extends 380cm along -X from its origin; orient +X from P0 -> P1 so -X stretches back from P1 to P0!
		const FRotator Orient = Delta.GetSafeNormal().Rotation();
		const float AgeFade = FMath::Clamp(1.0f - SegAge / 1.15f, 0.05f, 1.0f);
		const float BillowWidth = FMath::Lerp(0.42f, 1.35f, 1.0f - AgeFade) * AgeFade;
		Seg->SetWorldLocationAndRotation(P1, Orient);
		Seg->SetWorldScale3D(FVector(Len / 360.0f, BillowWidth, BillowWidth));
		Seg->SetVisibility(true);
	}
}

// ==============================================================================
// ATypeceptorMissile
// ==============================================================================
ATypeceptorMissile::ATypeceptorMissile()
{
	PrimaryActorTick.bCanEverTick = true;

	MissileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MissileMesh"));
	SetRootComponent(MissileMesh);
	MissileMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MissileMesh->SetRelativeScale3D(FVector(1.35f));

	PlumeCone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlumeCone"));
	PlumeCone->SetupAttachment(MissileMesh, TEXT("SOCKET_Trail"));
	PlumeCone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlumeCone->SetCastShadow(false);
	PlumeCone->SetRelativeScale3D(FVector(0.85f, 0.42f, 0.42f));

	MotorLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MotorLight"));
	MotorLight->SetupAttachment(MissileMesh);
	MotorLight->SetRelativeLocation(FVector(-180.0f, 0.0f, 0.0f));
	MotorLight->SetLightColor(FLinearColor(0.15f, 0.90f, 1.0f));
	MotorLight->SetIntensity(24000.0f);
	MotorLight->SetAttenuationRadius(1500.0f);
	MotorLight->SetCastShadows(false);

	SmokeTrailNiagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SmokeTrailNiagara"));
	SmokeTrailNiagara->SetupAttachment(MissileMesh, TEXT("SOCKET_Trail"));
	SmokeTrailNiagara->bAutoActivate = false;
}

void ATypeceptorMissile::LaunchAtTarget(ATypeceptorEnemy* InTarget, float InBaseForwardSpeed, float InSpeedMultiplier, bool bInHighExplosive)
{
	LockedTarget = InTarget;
	bHighExplosive = bInHighExplosive;
	MissileSpeed = (InBaseForwardSpeed + 14500.0f) * InSpeedMultiplier;
	TurnRateDeg = 320.0f * InSpeedMultiplier;

	if (InTarget)
	{
		LastKnownTargetPos = InTarget->GetActorLocation();
	}
	else
	{
		LastKnownTargetPos = GetActorLocation() + GetActorForwardVector() * 9000.0f;
	}

	// Dramatic Ace-Combat cold-launch outward/downward drop kick before snapping onto target arc!
	const float SideSign = (GetActorLocation().Y >= 0.0f) ? 1.0f : -1.0f;
	const FVector LaunchDir = (GetActorForwardVector() * 0.88f + GetActorRightVector() * (0.24f * SideSign) - GetActorUpVector() * 0.22f).GetSafeNormal();
	CurrentVelocity = LaunchDir * (MissileSpeed * 0.72f);
	SetActorRotation(LaunchDir.Rotation());
	LastTrailSamplePos = GetActorLocation();

	if (GetWorld())
	{
		FActorSpawnParameters TrailParams;
		TrailParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ATypeceptorSmokeTrailFX* Trail = GetWorld()->SpawnActor<ATypeceptorSmokeTrailFX>(ATypeceptorSmokeTrailFX::StaticClass(), GetActorLocation(), FRotator::ZeroRotator, TrailParams))
		{
			Trail->InitializeTrail(false);
			ActiveSmokeTrail = Trail;
		}
	}

	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_Missile_FoxTwo.SM_Missile_FoxTwo")))
	{
		MissileMesh->SetStaticMesh(Mesh);
	}
	if (UStaticMesh* AbMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_AfterburnerCone.SM_VFX_AfterburnerCone")))
	{
		PlumeCone->SetStaticMesh(AbMesh);
		if (UMaterialInterface* CyanMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_AfterburnerCyan.M_VFX_AfterburnerCyan")))
		{
			PlumeCone->SetMaterial(0, CyanMat);
		}
		else if (UMaterialInterface* FallbackCyan = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Cyan.M_Emissive_Cyan")))
		{
			PlumeCone->SetMaterial(0, FallbackCyan);
		}
	}

	if (UNiagaraSystem* TrailSys = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Typeceptor/VFX/NS_MissileTrail.NS_MissileTrail")))
	{
		SmokeTrailNiagara->SetAsset(TrailSys);
		SmokeTrailNiagara->Activate(true);
	}
}

void ATypeceptorMissile::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	FlightAge += DeltaTime;
	if (LockedTarget.IsValid())
	{
		LastKnownTargetPos = LockedTarget->GetActorLocation();
	}

	const FVector MyLoc = GetActorLocation();
	const FVector ToTarget = LastKnownTargetPos - MyLoc;
	const float DistSq = ToTarget.SizeSquared();

	// Guaranteed hit threshold (increases smoothly with flight time so missile never orbits forever)
	const float HitRadius = 320.0f + FlightAge * 180.0f;
	if (DistSq <= HitRadius * HitRadius || FlightAge >= 3.2f)
	{
		DetonateAt(LastKnownTargetPos);
		return;
	}

	// Accelerate rocket motor & curve sharply onto target after 0.09s pylon drop!
	const float CurSpeed = FMath::Lerp(MissileSpeed * 0.75f, MissileSpeed * 1.35f, FMath::Clamp(FlightAge * 2.2f, 0.0f, 1.0f));
	const FVector DesiredDir = ToTarget.GetSafeNormal();
	const float EffectiveTurnDeg = (FlightAge < 0.09f) ? 95.0f : (TurnRateDeg + FlightAge * 340.0f);
	const FVector NewDir = FMath::VInterpNormalRotationTo(CurrentVelocity.GetSafeNormal(), DesiredDir, DeltaTime, EffectiveTurnDeg);

	CurrentVelocity = NewDir * CurSpeed;
	const FVector NextLoc = MyLoc + CurrentVelocity * DeltaTime;

	// Check swept segment crossing target so fast missiles never tunnel past small drones/missiles!
	if (FMath::PointDistToSegment(LastKnownTargetPos, MyLoc, NextLoc) <= HitRadius)
	{
		DetonateAt(LastKnownTargetPos);
		return;
	}

	SetActorLocationAndRotation(NextLoc, NewDir.Rotation());

	if (ActiveSmokeTrail.IsValid() && FVector::DistSquared(NextLoc, LastTrailSamplePos) >= FMath::Square(320.0f))
	{
		LastTrailSamplePos = NextLoc;
		ActiveSmokeTrail->PushSamplePoint(NextLoc);
	}
}

void ATypeceptorMissile::DetonateAt(const FVector& DetonationLoc)
{
	if (ActiveSmokeTrail.IsValid())
	{
		ActiveSmokeTrail->PushSamplePoint(DetonationLoc);
		ActiveSmokeTrail->DetachAndFade();
	}

	float BlastScale = bHighExplosive ? 1.45f : 1.0f;
	FLinearColor BlastColor(1.0f, 0.55f, 0.14f);

	if (LockedTarget.IsValid())
	{
		ATypeceptorEnemy* HitEnemy = LockedTarget.Get();
		if (HitEnemy->EnemyKind == ETypeceptorEnemyKind::HeavyGunship || HitEnemy->EnemyKind == ETypeceptorEnemyKind::ArsenalBoss)
		{
			BlastScale *= 1.55f;
		}
		else if (HitEnemy->EnemyKind == ETypeceptorEnemyKind::IncomingMissile)
		{
			BlastScale *= 0.75f;
			BlastColor = FLinearColor(0.25f, 0.90f, 1.0f);
		}
		HitEnemy->ReceiveMissileImpact(DetonationLoc);
	}

	// HE Shockwave Warhead stuns nearby active enemies for 2.5s (never alters word spelling!)
	if (bHighExplosive && GetWorld())
	{
		for (TActorIterator<ATypeceptorEnemy> It(GetWorld()); It; ++It)
		{
			ATypeceptorEnemy* Other = *It;
			if (Other && Other != LockedTarget.Get() && FVector::DistSquared(Other->GetActorLocation(), DetonationLoc) <= FMath::Square(2600.0f))
			{
				Other->ApplyEmpStun(2.5f);
			}
		}
	}

	if (GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ATypeceptorExplosionFX* Boom = GetWorld()->SpawnActor<ATypeceptorExplosionFX>(ATypeceptorExplosionFX::StaticClass(), DetonationLoc, FRotator::ZeroRotator, Params))
		{
			Boom->InitializeExplosion(BlastScale, BlastColor);
		}
	}

	Destroy();
}
