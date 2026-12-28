#include "TypeceptorMissile.h"
#include "TypeceptorAssets.h"
#include "TypeceptorEnemy.h"
#include "TypeceptorJetPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "NiagaraComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "EngineUtils.h"

namespace
{
	// Use 12 lightweight un-ticked ribbon segments (out of 24 pre-allocated subobjects) for zero-hitch silky trails!
	constexpr int32 kActiveTrailSegments = 12;

	struct FMultiLobeExplosionState
	{
		TWeakObjectPtr<UStaticMeshComponent> Lobes[3];
		FVector LobeDrift[3];
		FRotator LobeSpin[3];
		float LobeScale[3];
	};
	TMap<TWeakObjectPtr<const ATypeceptorExplosionFX>, FMultiLobeExplosionState> GExplosionLobes;
}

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
	FireballCore->bDisallowNanite = true;
	FireballCore->PrimaryComponentTick.bCanEverTick = false;

	ShockwaveCone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShockwaveCone"));
	ShockwaveCone->SetupAttachment(Root);
	ShockwaveCone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShockwaveCone->SetCastShadow(false);
	ShockwaveCone->bDisallowNanite = true;
	ShockwaveCone->PrimaryComponentTick.bCanEverTick = false;

	BlastFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BlastFlashLight"));
	BlastFlashLight->SetupAttachment(Root);
	BlastFlashLight->SetLightColor(FLinearColor(1.0f, 0.52f, 0.12f));
	BlastFlashLight->SetIntensity(220000.0f);
	BlastFlashLight->SetAttenuationRadius(5200.0f);
	BlastFlashLight->SetCastShadows(false);

	for (int32 i = 0; i < 10; ++i)
	{
		UStaticMeshComponent* Shard = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DebrisShard_%d"), i));
		Shard->SetupAttachment(Root);
		Shard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shard->SetCastShadow(false);
		Shard->bDisallowNanite = true;
		Shard->PrimaryComponentTick.bCanEverTick = false;
		DebrisShards.Add(Shard);
	}
}

void ATypeceptorExplosionFX::InitializeExplosion(float InScaleMultiplier, const FLinearColor& InColor)
{
	const bool bSilentPrewarm = (InScaleMultiplier <= 0.05f);
	ScaleMul = FMath::Max(0.05f, InScaleMultiplier);
	MaxDuration = bSilentPrewarm ? 0.05f : 1.35f;

	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();

	BlastFlashLight->SetLightColor(InColor);
	BlastFlashLight->SetIntensity(bSilentPrewarm ? 0.0f : (240000.0f * ScaleMul));

	UStaticMesh* FireMesh = Assets.ExplosionCardMesh ? Assets.ExplosionCardMesh : Assets.ShieldSphereMesh;
	if (FireMesh)
	{
		FireballCore->SetStaticMesh(FireMesh);
		FireballCore->SetRelativeRotation(FRotator(FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(-18.f, 18.f), FMath::FRandRange(0.f, 360.f)));
		if (Assets.MatExplosionCore)
		{
			for (int32 m = 0; m < FMath::Max(1, FireballCore->GetNumMaterials()); ++m)
			{
				FireballCore->SetMaterial(m, Assets.MatExplosionCore);
			}
		}

		// Spawn 3 staggered asymmetric billowing fire & black-soot cloud lobes for full 3D pyrotechnic volume!
		if (!bSilentPrewarm)
		{
			for (auto It = GExplosionLobes.CreateIterator(); It; ++It)
			{
				if (!It.Key().IsValid()) It.RemoveCurrent();
			}
			FMultiLobeExplosionState& LSt = GExplosionLobes.FindOrAdd(this);
			for (int32 k = 0; k < 3; ++k)
			{
				UStaticMeshComponent* Lobe = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("PyroLobe_%d"), k));
				Lobe->PrimaryComponentTick.bCanEverTick = false;
				Lobe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Lobe->SetCastShadow(false);
				Lobe->bDisallowNanite = true;
				Lobe->SetStaticMesh(FireMesh);
				if (Assets.MatExplosionCore)
				{
					for (int32 m = 0; m < FMath::Max(1, Lobe->GetNumMaterials()); ++m)
					{
						Lobe->SetMaterial(m, Assets.MatExplosionCore);
					}
				}
				Lobe->SetupAttachment(Root);
				const FVector Off = FMath::VRand() * FMath::FRandRange(80.f, 210.f) * ScaleMul;
				Lobe->SetRelativeLocation(Off);
				Lobe->SetRelativeRotation(FRotator(FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(-45.f, 45.f), FMath::FRandRange(0.f, 360.f)));
				Lobe->SetRelativeScale3D(FVector(0.35f * ScaleMul));
				Lobe->RegisterComponent();
				LSt.Lobes[k] = Lobe;
				LSt.LobeDrift[k] = Off.GetSafeNormal() * FMath::FRandRange(220.f, 520.f) * ScaleMul + FVector(4200.f, 0.f, 240.f);
				LSt.LobeSpin[k] = FRotator(FMath::FRandRange(-38.f, 38.f), FMath::FRandRange(-38.f, 38.f), FMath::FRandRange(-65.f, 65.f));
				LSt.LobeScale[k] = FMath::FRandRange(0.75f, 1.15f);
			}
			MaxDuration = 1.65f;
		}
	}

	if (Assets.SonicBoomConeMesh)
	{
		ShockwaveCone->SetStaticMesh(Assets.SonicBoomConeMesh);
		ShockwaveCone->SetRelativeRotation(FRotator(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(-25.f, 25.f)));
		if (Assets.MatShockwave)
		{
			for (int32 m = 0; m < FMath::Max(1, ShockwaveCone->GetNumMaterials()); ++m)
			{
				ShockwaveCone->SetMaterial(m, Assets.MatShockwave);
			}
		}
	}

	DebrisVelocities.Reset(DebrisShards.Num());
	DebrisSpins.Reset(DebrisShards.Num());
	for (int32 i = 0; i < DebrisShards.Num(); ++i)
	{
		UStaticMesh* Chosen = (i % 2 == 0 || !Assets.DebrisMeshB) ? Assets.DebrisMeshA : Assets.DebrisMeshB;
		if (Chosen)
		{
			DebrisShards[i]->SetStaticMesh(Chosen);
			DebrisShards[i]->SetRelativeScale3D(FVector(FMath::FRandRange(1.4f, 2.8f) * ScaleMul));
			if (i < 4 && Assets.MatExplosionCore)
			{
				// Glowing molten white-hot inner core fragments!
				DebrisShards[i]->SetMaterial(0, Assets.MatExplosionCore);
			}
		}
		const FVector RandDir = FMath::VRand();
		DebrisVelocities.Add(RandDir * FMath::FRandRange(1200.0f, 3600.0f) * ScaleMul + FVector(6500.0f, 0.0f, 480.0f));
		DebrisSpins.Add(FRotator(FMath::FRandRange(-640.f, 640.f), FMath::FRandRange(-640.f, 640.f), FMath::FRandRange(-640.f, 640.f)));
	}

	if (!bSilentPrewarm)
	{
		if (Assets.SfxExplosion)
		{
			UGameplayStatics::PlaySound2D(this, Assets.SfxExplosion, FMath::Clamp(0.48f * ScaleMul, 0.36f, 0.68f), FMath::FRandRange(0.92f, 1.08f));
		}

		// Deliver crisp distance-scaled shockwave camera shake to the player's cockpit!
		if (ATypeceptorJetPawn* Jet = Cast<ATypeceptorJetPawn>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			const float Dist = FVector::Dist(Jet->GetActorLocation(), GetActorLocation());
			const float DistFactor = FMath::GetMappedRangeValueClamped(FVector2D(1200.0f, 9000.0f), FVector2D(1.0f, 0.30f), Dist);
			Jet->AddExplosionCameraShake(0.75f * ScaleMul * DistFactor);
		}
	}
}

void ATypeceptorExplosionFX::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Age += DeltaTime;
	const float T = FMath::Clamp(Age / MaxDuration, 0.0f, 1.0f);

	// Fast blinding pyrotechnic fireball expansion -> billowing dark fuel-smoke cloud dissipation!
	const float CoreRadius = FMath::Max(0.05f, (T < 0.14f)
		? FMath::Lerp(0.8f, 6.2f, T / 0.14f)
		: FMath::Lerp(6.2f, 0.12f, FMath::Pow((T - 0.14f) / 0.86f, 0.85f)));
	FireballCore->SetRelativeScale3D(FVector(CoreRadius * ScaleMul));
	FireballCore->AddLocalRotation(FRotator(0.0f, 0.0f, 28.0f * DeltaTime));
	FireballCore->SetVisibility(T < 0.88f);

	if (FMultiLobeExplosionState* LSt = GExplosionLobes.Find(this))
	{
		for (int32 k = 0; k < 3; ++k)
		{
			if (UStaticMeshComponent* Lobe = LSt->Lobes[k].Get())
			{
				Lobe->AddWorldOffset(LSt->LobeDrift[k] * DeltaTime);
				Lobe->AddLocalRotation(LSt->LobeSpin[k] * DeltaTime);
				const float LobeRad = FMath::Max(0.05f, (T < 0.22f)
					? FMath::Lerp(0.5f, 5.2f * LSt->LobeScale[k], T / 0.22f)
					: FMath::Lerp(5.2f * LSt->LobeScale[k], 0.15f, (T - 0.22f) / 0.78f));
				Lobe->SetRelativeScale3D(FVector(LobeRad * ScaleMul));
				Lobe->SetVisibility(T < 0.94f);
			}
		}
	}

	// Subtle expanding supersonic condensation shockwave ring
	const float SwRadius = FMath::Max(0.05f, FMath::Lerp(0.5f, 5.0f, FMath::Sqrt(T)) * ScaleMul);
	ShockwaveCone->SetRelativeScale3D(FVector(SwRadius * 0.24f, SwRadius, SwRadius));
	ShockwaveCone->SetVisibility(T < 0.32f);

	BlastFlashLight->SetIntensity(240000.0f * ScaleMul * FMath::Pow(1.0f - T, 2.8f));

	for (int32 i = 0; i < DebrisShards.Num(); ++i)
	{
		if (DebrisVelocities.IsValidIndex(i))
		{
			DebrisVelocities[i].Z -= 1500.0f * DeltaTime;
			DebrisShards[i]->AddWorldOffset(DebrisVelocities[i] * DeltaTime);
			DebrisShards[i]->AddLocalRotation(DebrisSpins[i] * DeltaTime);
			const FVector NewShardScale = DebrisShards[i]->GetRelativeScale3D() * FMath::Max(0.5f, 1.0f - DeltaTime * 0.68f);
			DebrisShards[i]->SetRelativeScale3D(FVector(
				FMath::Max(0.05f, NewShardScale.X),
				FMath::Max(0.05f, NewShardScale.Y),
				FMath::Max(0.05f, NewShardScale.Z)));
		}
	}

	if (Age >= MaxDuration)
	{
		GExplosionLobes.Remove(this);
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
	FlareCore->bDisallowNanite = true;
	FlareCore->PrimaryComponentTick.bCanEverTick = false;

	FlareLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlareLight"));
	FlareLight->SetupAttachment(FlareCore);
	FlareLight->SetLightColor(FLinearColor(1.0f, 0.78f, 0.22f));
	FlareLight->SetIntensity(48000.0f);
	FlareLight->SetAttenuationRadius(2000.0f);
	FlareLight->SetCastShadows(false);
}

void ATypeceptorFlareFX::InitializeFlare(const FVector& InVelocity)
{
	Velocity = InVelocity;
	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();
	if (Assets.ShieldSphereMesh)
	{
		FlareCore->SetStaticMesh(Assets.ShieldSphereMesh);
		FlareCore->SetRelativeScale3D(FVector(0.42f));
		if (Assets.MatEmissiveAmber)
		{
			FlareCore->SetMaterial(0, Assets.MatEmissiveAmber);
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
	FlareCore->SetRelativeScale3D(FVector(FMath::Max(0.04f, 0.42f * Fade)));
	FlareLight->SetIntensity(48000.0f * Fade);
	if (Age >= 1.55f)
	{
		FlareCore->SetVisibility(false);
		Destroy();
	}
}

// ==============================================================================
// ATypeceptorSmokeTrailFX (Zero-Stutter Preloaded 3D Curving Missile Contrail!)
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
		Seg->bDisallowNanite = true;
		Seg->PrimaryComponentTick.bCanEverTick = false;
		Seg->SetVisibility(false);
		RibbonSegments.Add(Seg);
	}
}

void ATypeceptorSmokeTrailFX::InitializeTrail(bool bEnemyRedTint)
{
	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();
	UStaticMesh* ConeMesh = Assets.AfterburnerConeMesh;
	// Realistic soft white-grey condensation smoke contrail for all air-to-air missiles!
	UMaterialInterface* SmokeMat = Assets.MatMissileSmoke ? Assets.MatMissileSmoke : Assets.MatShockwave;

	const int32 ActiveLimit = FMath::Min(kActiveTrailSegments, RibbonSegments.Num());
	for (int32 i = 0; i < ActiveLimit; ++i)
	{
		UStaticMeshComponent* Seg = RibbonSegments[i];
		if (ConeMesh) Seg->SetStaticMesh(ConeMesh);
		if (SmokeMat)
		{
			for (int32 m = 0; m < FMath::Max(1, Seg->GetNumMaterials()); ++m)
			{
				Seg->SetMaterial(m, SmokeMat);
			}
		}
	}

	KnotPoints.Reset(ActiveLimit + 2);
	KnotAges.Reset(ActiveLimit + 2);
	KnotPoints.Add(GetActorLocation());
	KnotAges.Add(0.0f);
}

void ATypeceptorSmokeTrailFX::PushSamplePoint(const FVector& NewPoint)
{
	const int32 MaxSegs = FMath::Min(kActiveTrailSegments, RibbonSegments.Num());
	if (KnotPoints.Num() >= MaxSegs + 1)
	{
		KnotPoints.RemoveAt(0, EAllowShrinking::No);
		KnotAges.RemoveAt(0, EAllowShrinking::No);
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
		if (DetachedTime >= 0.95f)
		{
			Destroy();
			return;
		}
	}

	const int32 ActiveLimit = FMath::Min(kActiveTrailSegments, RibbonSegments.Num());
	const int32 NumSegs = FMath::Min(ActiveLimit, KnotPoints.Num() - 1);
	for (int32 i = 0; i < ActiveLimit; ++i)
	{
		UStaticMeshComponent* Seg = RibbonSegments[i];
		if (i >= NumSegs)
		{
			if (Seg->IsVisible()) Seg->SetVisibility(false);
			continue;
		}

		const FVector P0 = KnotPoints[i];
		const FVector P1 = KnotPoints[i + 1];
		const FVector Delta = P1 - P0;
		const float Len = Delta.Size();
		const float SegAge = KnotAges[i];

		if (Len < 12.0f || SegAge > 0.95f)
		{
			if (Seg->IsVisible()) Seg->SetVisibility(false);
			continue;
		}

		const FRotator Orient = Delta.GetSafeNormal().Rotation();
		const float AgeFade = FMath::Clamp(1.0f - SegAge / 0.95f, 0.08f, 1.0f);
		const float BillowWidth = FMath::Max(0.05f, FMath::Lerp(0.45f, 1.45f, 1.0f - AgeFade) * AgeFade);
		Seg->SetWorldLocationAndRotation(P1, Orient);
		Seg->SetWorldScale3D(FVector(FMath::Max(0.05f, Len / 355.0f), BillowWidth, BillowWidth));
		if (!Seg->IsVisible()) Seg->SetVisibility(true);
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
	MissileMesh->SetRelativeScale3D(FVector(1.45f));
	MissileMesh->PrimaryComponentTick.bCanEverTick = false;

	PlumeCone = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlumeCone"));
	PlumeCone->SetupAttachment(MissileMesh, TEXT("SOCKET_Trail"));
	PlumeCone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlumeCone->SetCastShadow(false);
	PlumeCone->bDisallowNanite = true;
	PlumeCone->SetRelativeScale3D(FVector(1.15f, 0.48f, 0.48f));
	PlumeCone->PrimaryComponentTick.bCanEverTick = false;

	MotorLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MotorLight"));
	MotorLight->SetupAttachment(MissileMesh);
	MotorLight->SetRelativeLocation(FVector(-200.0f, 0.0f, 0.0f));
	MotorLight->SetLightColor(FLinearColor(1.0f, 0.68f, 0.28f));
	MotorLight->SetIntensity(38000.0f);
	MotorLight->SetAttenuationRadius(1800.0f);
	MotorLight->SetCastShadows(false);

	SmokeTrailNiagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SmokeTrailNiagara"));
	SmokeTrailNiagara->SetupAttachment(MissileMesh, TEXT("SOCKET_Trail"));
	SmokeTrailNiagara->bAutoActivate = false;
	SmokeTrailNiagara->PrimaryComponentTick.bCanEverTick = false;
}

void ATypeceptorMissile::LaunchAtTarget(ATypeceptorEnemy* InTarget, float InBaseForwardSpeed, float InSpeedMultiplier, bool bInHighExplosive)
{
	LockedTarget = InTarget;
	bHighExplosive = bInHighExplosive;
	MissileSpeed = (InBaseForwardSpeed + 26500.0f) * InSpeedMultiplier;
	TurnRateDeg = 360.0f * InSpeedMultiplier;

	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();
	if (Assets.MissileMesh)
	{
		MissileMesh->SetStaticMesh(Assets.MissileMesh);
	}
	if (Assets.AfterburnerConeMesh)
	{
		PlumeCone->SetStaticMesh(Assets.AfterburnerConeMesh);
		// Realistic solid-propellant bright orange-yellow rocket exhaust flame on PL-15!
		if (Assets.MatAfterburnerRed)
		{
			for (int32 m = 0; m < FMath::Max(1, PlumeCone->GetNumMaterials()); ++m)
			{
				PlumeCone->SetMaterial(m, Assets.MatAfterburnerRed);
			}
		}
	}
	if (SmokeTrailNiagara)
	{
		SmokeTrailNiagara->Deactivate();
		SmokeTrailNiagara->SetComponentTickEnabled(false);
	}

	if (InTarget)
	{
		LastKnownTargetPos = InTarget->GetActorLocation();
	}
	else
	{
		LastKnownTargetPos = GetActorLocation() + GetActorForwardVector() * 9000.0f;
	}

	// Dramatic Ace-Combat cold-launch outward/up-or-down arc kick before snapping onto corkscrew intercept!
	const float SideSign = (FMath::FRand() >= 0.5f) ? 1.0f : -1.0f;
	const float LoftZ = FMath::FRandRange(-0.24f, 0.28f);
	const FVector LaunchDir = (GetActorForwardVector() * 0.84f + GetActorRightVector() * (0.30f * SideSign) + GetActorUpVector() * LoftZ).GetSafeNormal();
	CurrentVelocity = LaunchDir * (MissileSpeed * 0.74f);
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

	const float HitRadius = 380.0f + FlightAge * 240.0f;
	if (DistSq <= HitRadius * HitRadius || FlightAge >= 3.6f)
	{
		DetonateAt(LastKnownTargetPos);
		return;
	}

	// Rocket motor boost + thrilling corkscrew spiral pursuit that tightens as missile closes in!
	const float CurSpeed = FMath::Lerp(MissileSpeed * 0.78f, MissileSpeed * 1.42f, FMath::Clamp(FlightAge * 2.5f, 0.0f, 1.0f));
	const float Dist = FMath::Sqrt(DistSq);
	const FVector RawDir = ToTarget / FMath::Max(1.0f, Dist);

	// Subtle helical corkscrew weave during mid-flight, converging to pinpoint accuracy within final 1200cm!
	const float SpiralFade = FMath::GetMappedRangeValueClamped(FVector2D(700.0f, 3200.0f), FVector2D(0.0f, 1.0f), Dist);
	const FVector OrthoRight = FVector::CrossProduct(RawDir, FVector::UpVector).GetSafeNormal();
	const FVector OrthoUp = FVector::CrossProduct(OrthoRight, RawDir).GetSafeNormal();
	const float SpiralPhase = FlightAge * 21.0f;
	const FVector DesiredDir = (RawDir + (OrthoRight * FMath::Cos(SpiralPhase) + OrthoUp * FMath::Sin(SpiralPhase)) * (0.14f * SpiralFade)).GetSafeNormal();

	const float EffectiveTurnDeg = (FlightAge < 0.08f) ? 110.0f : (TurnRateDeg + FlightAge * 420.0f);
	const FVector NewDir = FMath::VInterpNormalRotationTo(CurrentVelocity.GetSafeNormal(), DesiredDir, DeltaTime, EffectiveTurnDeg);

	CurrentVelocity = NewDir * CurSpeed;
	const FVector NextLoc = MyLoc + CurrentVelocity * DeltaTime;

	if (FMath::PointDistToSegment(LastKnownTargetPos, MyLoc, NextLoc) <= HitRadius)
	{
		DetonateAt(LastKnownTargetPos);
		return;
	}

	FRotator MissileRot = NewDir.Rotation();
	MissileRot.Roll = FlightAge * 720.0f; // Fast fin-stabilized spin!
	SetActorLocationAndRotation(NextLoc, MissileRot);

	// Pulsing rocket motor plume
	const float PlumePulse = 1.05f + 0.25f * FMath::Sin(FlightAge * 68.0f);
	PlumeCone->SetRelativeScale3D(FVector(1.25f * PlumePulse, 0.50f, 0.50f));

	if (ActiveSmokeTrail.IsValid() && FVector::DistSquared(NextLoc, LastTrailSamplePos) >= FMath::Square(360.0f))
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

	float BlastScale = (bHighExplosive ? 1.55f : 1.15f) * 1.28f;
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
			BlastScale *= 0.80f;
			BlastColor = FLinearColor(1.0f, 0.64f, 0.22f);
		}
		HitEnemy->ReceiveMissileImpact(DetonationLoc);
	}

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
