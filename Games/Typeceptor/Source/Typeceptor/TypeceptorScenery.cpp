#include "TypeceptorScenery.h"
#include "TypeceptorAssets.h"
#include "TypeceptorJetPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

namespace
{
	constexpr int32 kNumTerrainTiles = 10;
	constexpr int32 kNumCloudClusters = 24;
	constexpr int32 kNumFlankLandmarks = 18;
	constexpr int32 kNumFlyThroughArches = 5;
}

ATypeceptorSkyScenery::ATypeceptorSkyScenery()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
}

FString ATypeceptorSkyScenery::GetBiomeNameForWave(int32 WaveNumber)
{
	if (WaveNumber > 0 && WaveNumber % 5 == 0)
	{
		return TEXT("雷暴云渊");
	}
	switch ((FMath::Max(1, WaveNumber) - 1) % 5)
	{
	case 0: return TEXT("碧海浮岛");
	case 1: return TEXT("赤红峡谷");
	case 2: return TEXT("晚霞天城");
	case 3: return TEXT("极光星夜");
	default: return TEXT("雷暴云渊");
	}
}

FString ATypeceptorSkyScenery::GetBiomeSubtitleForWave(int32 WaveNumber)
{
	if (WaveNumber > 0 && WaveNumber % 5 == 0)
	{
		return TEXT("闪电风暴防线 · 巨型空中母舰决战");
	}
	switch ((FMath::Max(1, WaveNumber) - 1) % 5)
	{
	case 0: return TEXT("晴空碧海低空掠行 · 浮空群岛航线");
	case 1: return TEXT("红岩奇峰大峡谷 · 巨型石拱门穿行");
	case 2: return TEXT("黄金落日云海 · 浮空航标信标群");
	case 3: return TEXT("深空极光夜航 · 霓虹水晶阵列");
	default: return TEXT("高空雷暴云核 · 全速突防");
	}
}

void ATypeceptorSkyScenery::BeginPlay()
{
	Super::BeginPlay();

	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();
	UWorld* World = GetWorld();
	if (World)
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It) { CachedSun = *It; break; }
		for (TActorIterator<ASkyLight> It(World); It; ++It) { CachedSkyLight = *It; break; }
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It) { CachedFog = *It; break; }
		for (TActorIterator<AVolumetricCloud> It(World); It; ++It) { CachedVolCloud = *It; break; }
	}

	UMaterialInterface* BaseBiomeMat = Assets.MatEnvDynamicBiome ? Assets.MatEnvDynamicBiome : Assets.MatShieldCyan;
	if (BaseBiomeMat)
	{
		MidTerrain   = UMaterialInstanceDynamic::Create(BaseBiomeMat, this);
		MidRockMain  = UMaterialInstanceDynamic::Create(BaseBiomeMat, this);
		MidAccentTop = UMaterialInstanceDynamic::Create(BaseBiomeMat, this);
		MidCloud     = UMaterialInstanceDynamic::Create(BaseBiomeMat, this);
		MidGlowRing  = UMaterialInstanceDynamic::Create(BaseBiomeMat, this);
	}

	// Auto-detect imported FBX axis orientation from mesh bounding box so seamless tiling is 100% exact!
	TerrainTileLengthCm = 8000.0f;
	bRotateTerrain90 = false;
	if (Assets.EnvTerrainTileMesh)
	{
		const FBoxSphereBounds Bnds = Assets.EnvTerrainTileMesh->GetBounds();
		if (Bnds.BoxExtent.X > Bnds.BoxExtent.Y)
		{
			// FBX rotated 90 deg around Z: X extent is 16000 (width), Y extent is 4000 (length)
			bRotateTerrain90 = true;
			TerrainTileLengthCm = FMath::Max(2000.0f, Bnds.BoxExtent.Y * 2.0f);
		}
		else
		{
			bRotateTerrain90 = false;
			TerrainTileLengthCm = FMath::Max(2000.0f, Bnds.BoxExtent.X * 2.0f);
		}
	}

	APawn* Jet = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector BaseJetPos = Jet ? Jet->GetActorLocation() : FVector(0.0f, 0.0f, 180000.0f);

	auto MakeEnvComp = [&](const FString& Name, UStaticMesh* Mesh, UMaterialInterface* Mat) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, *Name);
		Comp->PrimaryComponentTick.bCanEverTick = false;
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		if (Mesh) Comp->SetStaticMesh(Mesh);
		if (Mat) Comp->SetMaterial(0, Mat);
		Comp->SetupAttachment(SceneRoot);
		Comp->SetUsingAbsoluteLocation(true);
		Comp->SetUsingAbsoluteRotation(true);
		Comp->SetUsingAbsoluteScale(true);
		Comp->RegisterComponent();
		return Comp;
	};

	// 1. 10 Seamless Scrolling Valley / Ocean / Mountain Corridor Tiles underneath & flanking the jet!
	if (Assets.EnvTerrainTileMesh)
	{
		const FRotator TileRot = bRotateTerrain90 ? FRotator(0.0f, 90.0f, 0.0f) : FRotator::ZeroRotator;
		for (int32 i = 0; i < kNumTerrainTiles; ++i)
		{
			UStaticMeshComponent* Tile = MakeEnvComp(FString::Printf(TEXT("TerrainTile_%d"), i), Assets.EnvTerrainTileMesh, MidTerrain);
			const float TileX = BaseJetPos.X + (i - 1) * TerrainTileLengthCm;
			Tile->SetWorldLocationAndRotation(FVector(TileX, 0.0f, BaseJetPos.Z - 4100.0f), TileRot);
			Tile->SetWorldScale3D(FVector(1.02f, 1.02f, 1.0f)); // 2% overlap hides any seam
			TerrainTiles.Add(Tile);
		}
	}

	// 2. 24 Low-Poly 3D Cumulus Cloud Clusters rushing past cockpit, wings, and lower sky!
	if (Assets.EnvCloudClusterMesh)
	{
		for (int32 i = 0; i < kNumCloudClusters; ++i)
		{
			UStaticMeshComponent* Cloud = MakeEnvComp(FString::Printf(TEXT("CloudCluster_%d"), i), Assets.EnvCloudClusterMesh, MidCloud);
			const float SpawnX = BaseJetPos.X + FMath::FRandRange(-2000.0f, 54000.0f);
			RecycleCloudComp(Cloud, SpawnX, BaseJetPos.Z, i);
			CloudClusters.Add(Cloud);
		}
	}

	// 3. 18 Flank Monument Landmarks (Floating Sky Islands & Futuristic Aerial Beacon Pylons)
	NextLandmarkSpawnX = BaseJetPos.X + 2500.0f;
	for (int32 i = 0; i < kNumFlankLandmarks; ++i)
	{
		FLandmarkSlot Slot;
		Slot.Kind = (i % 2 == 0) ? 0 : 1;
		Slot.BobPhase = FMath::FRandRange(0.0f, 6.28f);

		UStaticMesh* MeshA = (Slot.Kind == 0) ? Assets.EnvIslandRockMesh : Assets.EnvSkyPylonBodyMesh;
		UStaticMesh* MeshB = (Slot.Kind == 0) ? Assets.EnvIslandCapMesh : Assets.EnvSkyPylonRingMesh;
		UMaterialInterface* MatB = (Slot.Kind == 0) ? static_cast<UMaterialInterface*>(MidAccentTop) : static_cast<UMaterialInterface*>(MidGlowRing);

		Slot.PrimaryMesh = MakeEnvComp(FString::Printf(TEXT("LandmarkMain_%d"), i), MeshA, MidRockMain);
		Slot.SecondaryMesh = MakeEnvComp(FString::Printf(TEXT("LandmarkSub_%d"), i), MeshB, MatB);
		AllLandmarkComponents.Add(Slot.PrimaryMesh);
		AllLandmarkComponents.Add(Slot.SecondaryMesh);

		RecycleLandmarkSlot(Slot, NextLandmarkSpawnX, BaseJetPos.Z);
		NextLandmarkSpawnX += 3300.0f;
		Landmarks.Add(Slot);
	}

	// 4. 5 Colossal Fly-Through Canyon Arches / Sky Gates right across the flight corridor!
	NextArchSpawnX = BaseJetPos.X + 7500.0f;
	if (Assets.EnvCanyonArchMesh)
	{
		for (int32 i = 0; i < kNumFlyThroughArches; ++i)
		{
			FLandmarkSlot ArchSlot;
			ArchSlot.Kind = 2;
			ArchSlot.PrimaryMesh = MakeEnvComp(FString::Printf(TEXT("CanyonArch_%d"), i), Assets.EnvCanyonArchMesh, MidRockMain);
			AllLandmarkComponents.Add(ArchSlot.PrimaryMesh);

			RecycleLandmarkSlot(ArchSlot, NextArchSpawnX, BaseJetPos.Z);
			NextArchSpawnX += 11800.0f;
			Landmarks.Add(ArchSlot);
		}
	}

	TransitionToWaveBiome(1, true);
}

void ATypeceptorSkyScenery::RecycleCloudComp(UStaticMeshComponent* CloudComp, float SpawnWorldX, float BaseAltitudeZ, int32 Index)
{
	if (!CloudComp) return;

	// Keep the central dogfight corridor (|Y| < 3100, Z > -1500) unobstructed so enemy jets are ALWAYS 100% clear!
	const bool bWingLevel = (Index % 3 == 0);
	const float SideSign = (Index % 2 == 0) ? 1.0f : -1.0f;
	const float WorldY = bWingLevel
		? SideSign * FMath::FRandRange(3300.0f, 10800.0f)
		: FMath::FRandRange(-14500.0f, 14500.0f);
	const float WorldZ = BaseAltitudeZ + (bWingLevel ? FMath::FRandRange(-850.0f, 1650.0f) : FMath::FRandRange(-3500.0f, -1750.0f));
	const float UniformScale = FMath::FRandRange(0.95f, 2.15f);

	CloudComp->SetWorldLocationAndRotation(
		FVector(SpawnWorldX, WorldY, WorldZ),
		FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f));
	CloudComp->SetWorldScale3D(FVector(UniformScale * FMath::FRandRange(0.9f, 1.35f), UniformScale, UniformScale * 0.72f));
}

void ATypeceptorSkyScenery::RecycleLandmarkSlot(FLandmarkSlot& Slot, float SpawnWorldX, float BaseAltitudeZ)
{
	if (!Slot.PrimaryMesh) return;

	if (Slot.Kind == 2)
	{
		// Colossal Fly-Through Canyon Arch wide enough (Y scale 1.85..2.15 -> ~110m span!) to frame the entire enemy squadron cleanly!
		const float ArchYaw = (bRotateTerrain90 ? 90.0f : 0.0f) + FMath::FRandRange(-6.0f, 6.0f);
		const float LateralShift = FMath::FRandRange(-300.0f, 300.0f);
		const float ArchScaleZ = FMath::FRandRange(1.45f, 1.75f);
		const float ArchScaleY = FMath::FRandRange(1.85f, 2.15f);
		Slot.PrimaryMesh->SetWorldLocationAndRotation(
			FVector(SpawnWorldX, LateralShift, BaseAltitudeZ - 750.0f),
			FRotator(0.0f, ArchYaw, FMath::FRandRange(-3.0f, 3.0f)));
		Slot.PrimaryMesh->SetWorldScale3D(FVector(1.20f, ArchScaleY, ArchScaleZ));
		return;
	}

	// Flank Floating Islands & Futuristic Aerial Beacon Pylons outside |Y| >= 3500cm so dogfight visibility stays 100% clear!
	const float SideSign = (FMath::FRand() >= 0.5f) ? 1.0f : -1.0f;
	const float FlankY = SideSign * FMath::FRandRange(3500.0f, 11200.0f);
	const float Scale = (Slot.Kind == 0) ? FMath::FRandRange(1.15f, 2.35f) : FMath::FRandRange(1.05f, 1.65f);
	Slot.BaseZOffset = (Slot.Kind == 0)
		? FMath::FRandRange(-1400.0f, 1650.0f)
		: FMath::FRandRange(-2100.0f, 400.0f);

	const FRotator Rot(0.0f, (Slot.Kind == 0) ? FMath::FRandRange(0.0f, 360.0f) : (bRotateTerrain90 ? 90.0f : 0.0f), 0.0f);
	const FVector Pos(SpawnWorldX, FlankY, BaseAltitudeZ + Slot.BaseZOffset);

	Slot.PrimaryMesh->SetWorldLocationAndRotation(Pos, Rot);
	Slot.PrimaryMesh->SetWorldScale3D(FVector(Scale));
	if (Slot.SecondaryMesh)
	{
		Slot.SecondaryMesh->SetWorldLocationAndRotation(Pos, Rot);
		Slot.SecondaryMesh->SetWorldScale3D(FVector(Scale));
	}

	// Show/hide Island vs Pylon visibility cleanly according to current Stage Biome!
	bool bVisible = true;
	if (CurrentBiomeIndex == 0 && Slot.Kind == 1) bVisible = false; // Wave 1 pure natural Azure Islands
	if (CurrentBiomeIndex == 4 && Slot.Kind == 0) bVisible = false; // Boss Storm Fortress emphasizes Pylon Towers
	Slot.PrimaryMesh->SetVisibility(bVisible);
	if (Slot.SecondaryMesh) Slot.SecondaryMesh->SetVisibility(bVisible);
}

void ATypeceptorSkyScenery::TransitionToWaveBiome(int32 WaveNumber, bool bInstant)
{
	CurrentBiomeIndex = (WaveNumber > 0 && WaveNumber % 5 == 0) ? 4 : ((FMath::Max(1, WaveNumber) - 1) % 5);

	switch (CurrentBiomeIndex)
	{
	case 0: // 1. 碧海浮岛 (Azure Archipelago — Crisp Morning Sea & Lush Floating Islands)
		TgtTerrainCol   = FLinearColor(0.02f, 0.22f, 0.54f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.01f, 0.06f, 0.14f, 1.0f);
		TgtTerrainRough = 0.26f;
		TgtRockCol      = FLinearColor(0.42f, 0.45f, 0.50f, 1.0f);
		TgtRockMetal    = 0.08f;
		TgtCapCol       = FLinearColor(0.11f, 0.62f, 0.24f, 1.0f);
		TgtCapEmis      = FLinearColor(0.0f, 0.04f, 0.01f, 1.0f);
		TgtCloudCol     = FLinearColor(0.96f, 0.98f, 1.00f, 1.0f);
		TgtCloudEmis    = FLinearColor(0.24f, 0.32f, 0.42f, 1.0f);
		TgtRingEmis     = FLinearColor(0.2f, 4.5f, 6.0f, 1.0f);
		TgtSunCol       = FLinearColor(1.00f, 0.97f, 0.90f, 1.0f);
		TgtSunRot       = FRotator(-42.0f, -36.0f, 0.0f);
		TgtSunIntensity = 13.5f;
		TgtFogCol       = FLinearColor(0.14f, 0.46f, 0.82f, 1.0f);
		TgtFogDensity   = 0.0035f;
		break;

	case 1: // 2. 赤红峡谷 (Crimson Mesa Canyon — Towering Sandstone Cliffs & Desert Arches)
		TgtTerrainCol   = FLinearColor(0.56f, 0.18f, 0.07f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.06f, 0.015f, 0.005f, 1.0f);
		TgtTerrainRough = 0.86f;
		TgtRockCol      = FLinearColor(0.48f, 0.14f, 0.06f, 1.0f);
		TgtRockMetal    = 0.05f;
		TgtCapCol       = FLinearColor(0.86f, 0.48f, 0.16f, 1.0f);
		TgtCapEmis      = FLinearColor(0.08f, 0.03f, 0.0f, 1.0f);
		TgtCloudCol     = FLinearColor(1.00f, 0.86f, 0.70f, 1.0f);
		TgtCloudEmis    = FLinearColor(0.35f, 0.18f, 0.08f, 1.0f);
		TgtRingEmis     = FLinearColor(8.5f, 3.2f, 0.4f, 1.0f);
		TgtSunCol       = FLinearColor(1.00f, 0.80f, 0.52f, 1.0f);
		TgtSunRot       = FRotator(-25.0f, -58.0f, 0.0f);
		TgtSunIntensity = 14.5f;
		TgtFogCol       = FLinearColor(0.72f, 0.34f, 0.14f, 1.0f);
		TgtFogDensity   = 0.0055f;
		break;

	case 2: // 3. 晚霞天城 (Golden Sunset Citadel — Blazing Crimson-Gold Horizon & Beacon Spires)
		TgtTerrainCol   = FLinearColor(0.24f, 0.08f, 0.18f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.10f, 0.03f, 0.04f, 1.0f);
		TgtTerrainRough = 0.34f;
		TgtRockCol      = FLinearColor(0.28f, 0.24f, 0.32f, 1.0f);
		TgtRockMetal    = 0.55f;
		TgtCapCol       = FLinearColor(0.95f, 0.62f, 0.15f, 1.0f);
		TgtCapEmis      = FLinearColor(0.35f, 0.14f, 0.02f, 1.0f);
		TgtCloudCol     = FLinearColor(1.00f, 0.55f, 0.36f, 1.0f);
		TgtCloudEmis    = FLinearColor(0.48f, 0.16f, 0.08f, 1.0f);
		TgtRingEmis     = FLinearColor(11.0f, 4.8f, 0.6f, 1.0f);
		TgtSunCol       = FLinearColor(1.00f, 0.45f, 0.16f, 1.0f);
		TgtSunRot       = FRotator(-9.5f, -15.0f, 0.0f);
		TgtSunIntensity = 15.0f;
		TgtFogCol       = FLinearColor(0.65f, 0.20f, 0.26f, 1.0f);
		TgtFogDensity   = 0.0050f;
		break;

	case 3: // 4. 极光星夜 (Aurora Cyber Night — Deep Indigo Night, Neon Crystal Islands & Violet Rings)
		TgtTerrainCol   = FLinearColor(0.02f, 0.05f, 0.13f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.02f, 0.18f, 0.38f, 1.0f);
		TgtTerrainRough = 0.28f;
		TgtRockCol      = FLinearColor(0.07f, 0.10f, 0.18f, 1.0f);
		TgtRockMetal    = 0.78f;
		TgtCapCol       = FLinearColor(0.08f, 0.88f, 0.96f, 1.0f);
		TgtCapEmis      = FLinearColor(0.25f, 2.60f, 3.40f, 1.0f);
		TgtCloudCol     = FLinearColor(0.12f, 0.32f, 0.52f, 1.0f);
		TgtCloudEmis    = FLinearColor(0.06f, 0.42f, 0.62f, 1.0f);
		TgtRingEmis     = FLinearColor(4.2f, 0.8f, 12.5f, 1.0f);
		TgtSunCol       = FLinearColor(0.35f, 0.62f, 1.00f, 1.0f);
		TgtSunRot       = FRotator(-56.0f, 42.0f, 0.0f);
		TgtSunIntensity = 3.2f;
		TgtFogCol       = FLinearColor(0.02f, 0.08f, 0.22f, 1.0f);
		TgtFogDensity   = 0.0065f;
		break;

	default: // 5. 雷暴云渊 (Storm Fortress Boss — Obsidian Peaks, Red Radar Pylons & High-Altitude Lightning!)
		TgtTerrainCol   = FLinearColor(0.06f, 0.07f, 0.09f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.08f, 0.01f, 0.01f, 1.0f);
		TgtTerrainRough = 0.55f;
		TgtRockCol      = FLinearColor(0.13f, 0.14f, 0.17f, 1.0f);
		TgtRockMetal    = 0.72f;
		TgtCapCol       = FLinearColor(0.28f, 0.08f, 0.07f, 1.0f);
		TgtCapEmis      = FLinearColor(0.65f, 0.08f, 0.04f, 1.0f);
		TgtCloudCol     = FLinearColor(0.16f, 0.18f, 0.24f, 1.0f);
		TgtCloudEmis    = FLinearColor(0.04f, 0.06f, 0.10f, 1.0f);
		TgtRingEmis     = FLinearColor(13.5f, 0.7f, 0.35f, 1.0f);
		TgtSunCol       = FLinearColor(0.62f, 0.72f, 0.95f, 1.0f);
		TgtSunRot       = FRotator(-24.0f, 22.0f, 0.0f);
		TgtSunIntensity = 4.6f;
		TgtFogCol       = FLinearColor(0.08f, 0.09f, 0.14f, 1.0f);
		TgtFogDensity   = 0.0075f;
		break;
	}

	// Refresh landmark visibility for the new biome immediately
	for (FLandmarkSlot& Slot : Landmarks)
	{
		if (!Slot.PrimaryMesh || Slot.Kind == 2) continue;
		bool bVis = true;
		if (CurrentBiomeIndex == 0 && Slot.Kind == 1) bVis = false;
		if (CurrentBiomeIndex == 4 && Slot.Kind == 0) bVis = false;
		Slot.PrimaryMesh->SetVisibility(bVis);
		if (Slot.SecondaryMesh) Slot.SecondaryMesh->SetVisibility(bVis);
	}

	if (bInstant)
	{
		CurTerrainCol   = TgtTerrainCol;
		CurTerrainEmis  = TgtTerrainEmis;
		CurTerrainRough = TgtTerrainRough;
		CurRockCol      = TgtRockCol;
		CurRockMetal    = TgtRockMetal;
		CurCapCol       = TgtCapCol;
		CurCapEmis      = TgtCapEmis;
		CurCloudCol     = TgtCloudCol;
		CurCloudEmis    = TgtCloudEmis;
		CurRingEmis     = TgtRingEmis;
		CurSunCol       = TgtSunCol;
		CurSunRot       = TgtSunRot;
		CurSunIntensity = TgtSunIntensity;
		CurFogCol       = TgtFogCol;
		CurFogDensity   = TgtFogDensity;
	}
}

void ATypeceptorSkyScenery::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float Dt = FMath::Clamp(DeltaTime, 0.001f, 0.05f);
	ElapsedTime += Dt;

	APawn* Jet = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Jet) return;
	const FVector JetPos = Jet->GetActorLocation();

	// 1. Smoothly morph all 5 dynamic biome materials & sky atmosphere lighting!
	const float LerpSpd = 1.65f;
	CurTerrainCol   = FMath::CInterpTo(CurTerrainCol, TgtTerrainCol, Dt, LerpSpd);
	CurTerrainEmis  = FMath::CInterpTo(CurTerrainEmis, TgtTerrainEmis, Dt, LerpSpd);
	CurTerrainRough = FMath::FInterpTo(CurTerrainRough, TgtTerrainRough, Dt, LerpSpd);
	CurRockCol      = FMath::CInterpTo(CurRockCol, TgtRockCol, Dt, LerpSpd);
	CurRockMetal    = FMath::FInterpTo(CurRockMetal, TgtRockMetal, Dt, LerpSpd);
	CurCapCol       = FMath::CInterpTo(CurCapCol, TgtCapCol, Dt, LerpSpd);
	CurCapEmis      = FMath::CInterpTo(CurCapEmis, TgtCapEmis, Dt, LerpSpd);
	CurCloudCol     = FMath::CInterpTo(CurCloudCol, TgtCloudCol, Dt, LerpSpd);
	CurCloudEmis    = FMath::CInterpTo(CurCloudEmis, TgtCloudEmis, Dt, LerpSpd);
	CurRingEmis     = FMath::CInterpTo(CurRingEmis, TgtRingEmis, Dt, LerpSpd);
	CurSunCol       = FMath::CInterpTo(CurSunCol, TgtSunCol, Dt, LerpSpd);
	CurSunRot       = FMath::RInterpTo(CurSunRot, TgtSunRot, Dt, 0.9f);
	CurSunIntensity = FMath::FInterpTo(CurSunIntensity, TgtSunIntensity, Dt, LerpSpd);
	CurFogCol       = FMath::CInterpTo(CurFogCol, TgtFogCol, Dt, LerpSpd);
	CurFogDensity   = FMath::FInterpTo(CurFogDensity, TgtFogDensity, Dt, LerpSpd);

	// Periodic thunder-storm lightning flash during Storm Fortress Boss stages!
	if (CurrentBiomeIndex == 4)
	{
		StormLightningTimer -= Dt;
		if (StormLightningTimer <= 0.0f)
		{
			StormLightningFlash = 1.0f;
			StormLightningTimer = FMath::FRandRange(2.8f, 5.6f);
		}
	}
	StormLightningFlash = FMath::FInterpTo(StormLightningFlash, 0.0f, Dt, 9.0f);

	if (MidTerrain)
	{
		MidTerrain->SetVectorParameterValue(TEXT("BaseColor"), CurTerrainCol);
		MidTerrain->SetVectorParameterValue(TEXT("EmissiveColor"), CurTerrainEmis);
		MidTerrain->SetScalarParameterValue(TEXT("Roughness"), CurTerrainRough);
	}
	if (MidRockMain)
	{
		MidRockMain->SetVectorParameterValue(TEXT("BaseColor"), CurRockCol);
		MidRockMain->SetScalarParameterValue(TEXT("Metallic"), CurRockMetal);
	}
	if (MidAccentTop)
	{
		MidAccentTop->SetVectorParameterValue(TEXT("BaseColor"), CurCapCol);
		MidAccentTop->SetVectorParameterValue(TEXT("EmissiveColor"), CurCapEmis);
	}
	if (MidCloud)
	{
		MidCloud->SetVectorParameterValue(TEXT("BaseColor"), CurCloudCol);
		MidCloud->SetVectorParameterValue(TEXT("EmissiveColor"), CurCloudEmis + FLinearColor(0.55f, 0.72f, 1.0f) * (StormLightningFlash * 1.6f));
	}
	if (MidGlowRing)
	{
		const float BeaconPulse = 0.85f + 0.30f * FMath::Sin(ElapsedTime * 6.5f);
		MidGlowRing->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor::White);
		MidGlowRing->SetVectorParameterValue(TEXT("EmissiveColor"), CurRingEmis * BeaconPulse);
	}

	if (CachedSun.IsValid())
	{
		CachedSun->SetActorRotation(CurSunRot);
		if (UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(CachedSun->GetLightComponent()))
		{
			DLC->SetLightColor(CurSunCol);
			DLC->SetIntensity(CurSunIntensity + StormLightningFlash * 24.0f);
		}
	}
	if (CachedFog.IsValid() && CachedFog->GetComponent())
	{
		CachedFog->GetComponent()->SetFogInscatteringColor(CurFogCol);
		CachedFog->GetComponent()->SetFogDensity(CurFogDensity);
	}

	// 2. Recycle Seamless Scrolling Terrain/Ocean Corridor Tiles!
	for (UStaticMeshComponent* Tile : TerrainTiles)
	{
		if (!Tile) continue;
		FVector Loc = Tile->GetComponentLocation();
		while (Loc.X < JetPos.X - TerrainTileLengthCm * 1.5f)
		{
			Loc.X += TerrainTileLengthCm * TerrainTiles.Num();
		}
		Loc.Z = JetPos.Z - 4100.0f;
		Tile->SetWorldLocation(Loc);
	}

	// 3. Recycle 24 3D Cumulus Cloud Clusters rushing past the fighter jet!
	for (int32 i = 0; i < CloudClusters.Num(); ++i)
	{
		UStaticMeshComponent* Cloud = CloudClusters[i];
		if (!Cloud) continue;
		if (Cloud->GetComponentLocation().X < JetPos.X - 3600.0f)
		{
			RecycleCloudComp(Cloud, JetPos.X + FMath::FRandRange(46000.0f, 58000.0f), JetPos.Z, i);
		}
	}

	// 4. Recycle Flank Floating Islands, Beacon Pylons & Colossal Fly-Through Canyon Arches!
	for (FLandmarkSlot& Slot : Landmarks)
	{
		if (!Slot.PrimaryMesh) continue;
		const FVector CurLoc = Slot.PrimaryMesh->GetComponentLocation();

		if (Slot.Kind == 0 && CurLoc.X >= JetPos.X - 4200.0f)
		{
			// Gentle floating bob on sky islands
			const float BobZ = JetPos.Z + Slot.BaseZOffset + FMath::Sin(ElapsedTime * 1.3f + Slot.BobPhase) * 95.0f;
			FVector NewLoc = CurLoc;
			NewLoc.Z = BobZ;
			Slot.PrimaryMesh->SetWorldLocation(NewLoc);
			if (Slot.SecondaryMesh) Slot.SecondaryMesh->SetWorldLocation(NewLoc);
		}

		if (CurLoc.X < JetPos.X - 4500.0f)
		{
			if (Slot.Kind == 2)
			{
				NextArchSpawnX = FMath::Max(NextArchSpawnX, JetPos.X + 44000.0f) + FMath::FRandRange(10500.0f, 14500.0f);
				RecycleLandmarkSlot(Slot, NextArchSpawnX, JetPos.Z);
			}
			else
			{
				NextLandmarkSpawnX = FMath::Max(NextLandmarkSpawnX, JetPos.X + 48000.0f) + FMath::FRandRange(2600.0f, 3800.0f);
				RecycleLandmarkSlot(Slot, NextLandmarkSpawnX, JetPos.Z);
			}
		}
	}
}
