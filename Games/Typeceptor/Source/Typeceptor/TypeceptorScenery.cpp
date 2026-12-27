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
	constexpr int32 kNumCloudClusters = 22;
	constexpr int32 kNumMountainMassifs = 18;
	constexpr float kTerrainTileScaleX = 1.36f;
	constexpr float kTerrainTileScaleY = 1.55f;
	constexpr float kTerrainTileScaleZ = 0.88f;
	constexpr float kSeaFloorOffsetZ   = -7800.0f;

	FLinearColor GCurPeakCol(0.55f, 0.60f, 0.66f, 1.0f);
	FLinearColor GTgtPeakCol(0.55f, 0.60f, 0.66f, 1.0f);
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
		return TEXT("雷暴锋面");
	}
	switch ((FMath::Max(1, WaveNumber) - 1) % 5)
	{
	case 0: return TEXT("东海碧波");
	case 1: return TEXT("昆仑雪岭");
	case 2: return TEXT("大漠落日");
	case 3: return TEXT("破晓云海");
	default: return TEXT("雷暴锋面");
	}
}

FString ATypeceptorSkyScenery::GetBiomeSubtitleForWave(int32 WaveNumber)
{
	if (WaveNumber > 0 && WaveNumber % 5 == 0)
	{
		return TEXT("远洋雷暴防线 · 拦截 B-2 幽灵隐身战略轰炸机");
	}
	switch ((FMath::Max(1, WaveNumber) - 1) % 5)
	{
	case 0: return TEXT("东海防空识别区 · 歼-20 远海制空巡航");
	case 1: return TEXT("高原雪山峡谷 · 超音速低空突防");
	case 2: return TEXT("西北戈壁大峡谷 · 黄昏实战拦截");
	case 3: return TEXT("平流层破晓晨曦 · 隐身超视距猎杀");
	default: return TEXT("风暴雷云空域 · 全天候国土防空");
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

	if (Assets.MatEnvDynamicBiome)
	{
		MidTerrain  = UMaterialInstanceDynamic::Create(Assets.MatEnvDynamicBiome, this);
		MidRockMain = UMaterialInstanceDynamic::Create(Assets.MatEnvDynamicBiome, this);
	}
	UMaterialInterface* CloudBaseMat = Assets.MatEnvRealisticCloud ? Assets.MatEnvRealisticCloud : Assets.MatEnvDynamicBiome;
	if (CloudBaseMat)
	{
		MidCloud = UMaterialInstanceDynamic::Create(CloudBaseMat, this);
	}

	TerrainTileLengthCm = 12000.0f;
	bRotateTerrain90 = false;
	if (Assets.EnvTerrainTileMesh)
	{
		const FBoxSphereBounds Bnds = Assets.EnvTerrainTileMesh->GetBounds();
		if (Bnds.BoxExtent.X > Bnds.BoxExtent.Y)
		{
			bRotateTerrain90 = true;
			TerrainTileLengthCm = FMath::Max(4000.0f, Bnds.BoxExtent.Y * 2.0f);
		}
		else
		{
			bRotateTerrain90 = false;
			TerrainTileLengthCm = FMath::Max(4000.0f, Bnds.BoxExtent.X * 2.0f);
		}
	}
	TerrainTileLengthCm *= (kTerrainTileScaleX * 0.985f);

	APawn* Jet = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector BaseJetPos = Jet ? Jet->GetActorLocation() : FVector(0.0f, 0.0f, 180000.0f);

	auto MakeEnvComp = [&](const FString& Name, UStaticMesh* Mesh, UMaterialInterface* Mat) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, *Name);
		Comp->PrimaryComponentTick.bCanEverTick = false;
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->bDisallowNanite = true;
		if (Mesh) Comp->SetStaticMesh(Mesh);
		if (Mat) Comp->SetMaterial(0, Mat);
		Comp->SetupAttachment(SceneRoot);
		Comp->SetUsingAbsoluteLocation(true);
		Comp->SetUsingAbsoluteRotation(true);
		Comp->SetUsingAbsoluteScale(true);
		Comp->RegisterComponent();
		return Comp;
	};

	// 1. 10 Seamless Normal-Mapped Ocean / Eroded Mountain Corridor Tiles below the jet!
	if (Assets.EnvTerrainTileMesh)
	{
		const FRotator TileRot = bRotateTerrain90 ? FRotator(0.0f, 90.0f, 0.0f) : FRotator::ZeroRotator;
		for (int32 i = 0; i < kNumTerrainTiles; ++i)
		{
			UStaticMeshComponent* Tile = MakeEnvComp(FString::Printf(TEXT("TerrainTile_%d"), i), Assets.EnvTerrainTileMesh, MidTerrain);
			const float TileX = BaseJetPos.X + (i - 1) * TerrainTileLengthCm;
			Tile->SetWorldLocationAndRotation(FVector(TileX, 0.0f, BaseJetPos.Z + kSeaFloorOffsetZ), TileRot);
			Tile->SetWorldScale3D(FVector(kTerrainTileScaleX, kTerrainTileScaleY, kTerrainTileScaleZ));
			TerrainTiles.Add(Tile);
		}
	}

	// 2. 22 Soft Translucent Realistic 3D Cloud Banks drifting across the airspace!
	if (Assets.EnvCloudClusterMesh)
	{
		for (int32 i = 0; i < kNumCloudClusters; ++i)
		{
			UStaticMeshComponent* Cloud = MakeEnvComp(FString::Printf(TEXT("CloudCluster_%d"), i), Assets.EnvCloudClusterMesh, MidCloud);
			const float SpawnX = BaseJetPos.X + FMath::FRandRange(-2000.0f, 68000.0f);
			RecycleCloudComp(Cloud, SpawnX, BaseJetPos.Z, i);
			CloudClusters.Add(Cloud);
		}
	}

	// 3. 18 Grounded Eroded Alpine / Coastal / Desert Mountain Massif Peaks along both flanks!
	NextLandmarkSpawnX = BaseJetPos.X + 2000.0f;
	if (Assets.EnvIslandRockMesh)
	{
		for (int32 i = 0; i < kNumMountainMassifs; ++i)
		{
			FLandmarkSlot Slot;
			Slot.Kind = 0;
			Slot.PrimaryMesh = MakeEnvComp(FString::Printf(TEXT("MountainPeak_%d"), i), Assets.EnvIslandRockMesh, MidRockMain);
			AllLandmarkComponents.Add(Slot.PrimaryMesh);

			RecycleLandmarkSlot(Slot, NextLandmarkSpawnX, BaseJetPos.Z);
			NextLandmarkSpawnX += 4200.0f;
			Landmarks.Add(Slot);
		}
	}

	TransitionToWaveBiome(1, true);
}

void ATypeceptorSkyScenery::RecycleCloudComp(UStaticMeshComponent* CloudComp, float SpawnWorldX, float BaseAltitudeZ, int32 Index)
{
	if (!CloudComp) return;

	const bool bHighFlank = (Index % 3 == 0);
	const float SideSign = (Index % 2 == 0) ? 1.0f : -1.0f;
	const float WorldY = bHighFlank
		? SideSign * FMath::FRandRange(5800.0f, 18500.0f)
		: FMath::FRandRange(-22000.0f, 22000.0f);
	const float WorldZ = BaseAltitudeZ + (bHighFlank ? FMath::FRandRange(-1200.0f, 2200.0f) : FMath::FRandRange(-5200.0f, -2600.0f));
	const float ScaleX = FMath::FRandRange(1.4f, 3.1f);
	const float ScaleY = FMath::FRandRange(1.5f, 3.2f);
	const float ScaleZ = FMath::FRandRange(0.55f, 1.15f);

	CloudComp->SetWorldLocationAndRotation(
		FVector(SpawnWorldX, WorldY, WorldZ),
		FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f));
	CloudComp->SetWorldScale3D(FVector(ScaleX, ScaleY, ScaleZ));
}

void ATypeceptorSkyScenery::RecycleLandmarkSlot(FLandmarkSlot& Slot, float SpawnWorldX, float BaseAltitudeZ)
{
	if (!Slot.PrimaryMesh) return;

	// Realistic grounded mountain massifs rising from the sea/valley floor along wide flanks!
	const float SideSign = (FMath::FRand() >= 0.5f) ? 1.0f : -1.0f;
	const float FlankY = SideSign * FMath::FRandRange(12800.0f, 26500.0f);
	const float ScaleXY = FMath::FRandRange(1.65f, 2.85f);
	const float ScaleZ = FMath::FRandRange(1.25f, 2.15f);
	Slot.BaseZOffset = kSeaFloorOffsetZ + 180.0f;

	Slot.PrimaryMesh->SetWorldLocationAndRotation(
		FVector(SpawnWorldX, FlankY, BaseAltitudeZ + Slot.BaseZOffset),
		FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f));
	Slot.PrimaryMesh->SetWorldScale3D(FVector(ScaleXY, ScaleXY, ScaleZ));
	Slot.PrimaryMesh->SetVisibility(true);
}

void ATypeceptorSkyScenery::TransitionToWaveBiome(int32 WaveNumber, bool bInstant)
{
	CurrentBiomeIndex = (WaveNumber > 0 && WaveNumber % 5 == 0) ? 4 : ((FMath::Max(1, WaveNumber) - 1) % 5);

	switch (CurrentBiomeIndex)
	{
	case 0: // 1. 东海碧波 (Realistic Deep Pacific Sea + Lush Coastal Granite Islands + Marine Cumulus)
		TgtTerrainCol   = FLinearColor(0.014f, 0.075f, 0.165f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.0f, 0.006f, 0.014f, 1.0f);
		TgtTerrainRough = 0.14f;
		TgtRockCol      = FLinearColor(0.065f, 0.098f, 0.082f, 1.0f);
		GTgtPeakCol     = FLinearColor(0.22f, 0.24f, 0.23f, 1.0f);
		TgtRockMetal    = 0.03f;
		TgtCloudCol     = FLinearColor(0.92f, 0.95f, 1.00f, 1.0f);
		TgtSunCol       = FLinearColor(1.00f, 0.97f, 0.92f, 1.0f);
		TgtSunRot       = FRotator(-38.0f, -32.0f, 0.0f);
		TgtSunIntensity = 10.5f;
		TgtFogCol       = FLinearColor(0.32f, 0.48f, 0.68f, 1.0f);
		TgtFogDensity   = 0.0036f;
		break;

	case 1: // 2. 昆仑雪岭 (Realistic Glacial River Valley + Dark Kunlun Slate + Crisp Alpine Snow Caps)
		TgtTerrainCol   = FLinearColor(0.045f, 0.13f, 0.20f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.005f, 0.01f, 0.018f, 1.0f);
		TgtTerrainRough = 0.22f;
		TgtRockCol      = FLinearColor(0.13f, 0.15f, 0.18f, 1.0f);
		GTgtPeakCol     = FLinearColor(0.74f, 0.78f, 0.85f, 1.0f);
		TgtRockMetal    = 0.04f;
		TgtCloudCol     = FLinearColor(0.94f, 0.97f, 1.00f, 1.0f);
		TgtSunCol       = FLinearColor(0.96f, 0.98f, 1.00f, 1.0f);
		TgtSunRot       = FRotator(-32.0f, -54.0f, 0.0f);
		TgtSunIntensity = 11.2f;
		TgtFogCol       = FLinearColor(0.48f, 0.60f, 0.75f, 1.0f);
		TgtFogDensity   = 0.0044f;
		break;

	case 2: // 3. 大漠落日 (Realistic Northwest Gobi River/Salt Basin & Red-Ochre Sandstone Mountains)
		TgtTerrainCol   = FLinearColor(0.14f, 0.09f, 0.055f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.01f, 0.004f, 0.001f, 1.0f);
		TgtTerrainRough = 0.36f;
		TgtRockCol      = FLinearColor(0.19f, 0.105f, 0.062f, 1.0f);
		GTgtPeakCol     = FLinearColor(0.40f, 0.23f, 0.13f, 1.0f);
		TgtRockMetal    = 0.03f;
		TgtCloudCol     = FLinearColor(0.96f, 0.72f, 0.52f, 1.0f);
		TgtSunCol       = FLinearColor(1.00f, 0.66f, 0.36f, 1.0f);
		TgtSunRot       = FRotator(-11.5f, -20.0f, 0.0f);
		TgtSunIntensity = 11.0f;
		TgtFogCol       = FLinearColor(0.54f, 0.36f, 0.23f, 1.0f);
		TgtFogDensity   = 0.0048f;
		break;

	case 3: // 4. 破晓云海 (Realistic Pre-Dawn Sea Strait & Dark Indigo Ridge Silhouettes)
		TgtTerrainCol   = FLinearColor(0.018f, 0.035f, 0.075f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.003f, 0.006f, 0.014f, 1.0f);
		TgtTerrainRough = 0.18f;
		TgtRockCol      = FLinearColor(0.045f, 0.065f, 0.105f, 1.0f);
		GTgtPeakCol     = FLinearColor(0.18f, 0.24f, 0.34f, 1.0f);
		TgtRockMetal    = 0.05f;
		TgtCloudCol     = FLinearColor(0.46f, 0.54f, 0.68f, 1.0f);
		TgtSunCol       = FLinearColor(0.72f, 0.82f, 1.00f, 1.0f);
		TgtSunRot       = FRotator(-16.0f, 34.0f, 0.0f);
		TgtSunIntensity = 6.2f;
		TgtFogCol       = FLinearColor(0.11f, 0.17f, 0.28f, 1.0f);
		TgtFogDensity   = 0.0052f;
		break;

	default: // 5. 雷暴锋面 (Realistic Storm-Tossed Ocean, Wet Black Basalt Peaks & Sheet Lightning!)
		TgtTerrainCol   = FLinearColor(0.018f, 0.032f, 0.048f, 1.0f);
		TgtTerrainEmis  = FLinearColor(0.0f, 0.004f, 0.008f, 1.0f);
		TgtTerrainRough = 0.20f;
		TgtRockCol      = FLinearColor(0.048f, 0.055f, 0.065f, 1.0f);
		GTgtPeakCol     = FLinearColor(0.13f, 0.15f, 0.18f, 1.0f);
		TgtRockMetal    = 0.06f;
		TgtCloudCol     = FLinearColor(0.24f, 0.27f, 0.32f, 1.0f);
		TgtSunCol       = FLinearColor(0.68f, 0.76f, 0.90f, 1.0f);
		TgtSunRot       = FRotator(-24.0f, 22.0f, 0.0f);
		TgtSunIntensity = 5.2f;
		TgtFogCol       = FLinearColor(0.11f, 0.14f, 0.19f, 1.0f);
		TgtFogDensity   = 0.0068f;
		break;
	}

	if (bInstant)
	{
		CurTerrainCol   = TgtTerrainCol;
		CurTerrainEmis  = TgtTerrainEmis;
		CurTerrainRough = TgtTerrainRough;
		CurRockCol      = TgtRockCol;
		GCurPeakCol     = GTgtPeakCol;
		CurRockMetal    = TgtRockMetal;
		CurCloudCol     = TgtCloudCol;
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

	const float LerpSpd = 1.45f;
	CurTerrainCol   = FMath::CInterpTo(CurTerrainCol, TgtTerrainCol, Dt, LerpSpd);
	CurTerrainEmis  = FMath::CInterpTo(CurTerrainEmis, TgtTerrainEmis, Dt, LerpSpd);
	CurTerrainRough = FMath::FInterpTo(CurTerrainRough, TgtTerrainRough, Dt, LerpSpd);
	CurRockCol      = FMath::CInterpTo(CurRockCol, TgtRockCol, Dt, LerpSpd);
	GCurPeakCol     = FMath::CInterpTo(GCurPeakCol, GTgtPeakCol, Dt, LerpSpd);
	CurRockMetal    = FMath::FInterpTo(CurRockMetal, TgtRockMetal, Dt, LerpSpd);
	CurCloudCol     = FMath::CInterpTo(CurCloudCol, TgtCloudCol, Dt, LerpSpd);
	CurSunCol       = FMath::CInterpTo(CurSunCol, TgtSunCol, Dt, LerpSpd);
	CurSunRot       = FMath::RInterpTo(CurSunRot, TgtSunRot, Dt, 0.85f);
	CurSunIntensity = FMath::FInterpTo(CurSunIntensity, TgtSunIntensity, Dt, LerpSpd);
	CurFogCol       = FMath::CInterpTo(CurFogCol, TgtFogCol, Dt, LerpSpd);
	CurFogDensity   = FMath::FInterpTo(CurFogDensity, TgtFogDensity, Dt, LerpSpd);

	if (CurrentBiomeIndex == 4)
	{
		StormLightningTimer -= Dt;
		if (StormLightningTimer <= 0.0f)
		{
			StormLightningFlash = 1.0f;
			StormLightningTimer = FMath::FRandRange(3.2f, 6.4f);
		}
	}
	StormLightningFlash = FMath::FInterpTo(StormLightningFlash, 0.0f, Dt, 9.0f);

	const float SeaSurfaceZ = JetPos.Z + kSeaFloorOffsetZ + 260.0f;
	if (MidTerrain)
	{
		MidTerrain->SetVectorParameterValue(TEXT("BaseColor"), CurTerrainCol);
		MidTerrain->SetVectorParameterValue(TEXT("RockColor"), CurRockCol);
		MidTerrain->SetVectorParameterValue(TEXT("PeakColor"), GCurPeakCol);
		MidTerrain->SetVectorParameterValue(TEXT("EmissiveColor"), CurTerrainEmis);
		MidTerrain->SetScalarParameterValue(TEXT("Roughness"), CurTerrainRough);
		MidTerrain->SetScalarParameterValue(TEXT("Metallic"), CurRockMetal);
		MidTerrain->SetScalarParameterValue(TEXT("SeaLevelZ"), SeaSurfaceZ);
	}
	if (MidRockMain)
	{
		MidRockMain->SetVectorParameterValue(TEXT("BaseColor"), CurTerrainCol);
		MidRockMain->SetVectorParameterValue(TEXT("RockColor"), CurRockCol);
		MidRockMain->SetVectorParameterValue(TEXT("PeakColor"), GCurPeakCol);
		MidRockMain->SetScalarParameterValue(TEXT("Roughness"), CurTerrainRough);
		MidRockMain->SetScalarParameterValue(TEXT("Metallic"), CurRockMetal);
		MidRockMain->SetScalarParameterValue(TEXT("SeaLevelZ"), SeaSurfaceZ);
	}
	if (MidCloud)
	{
		MidCloud->SetVectorParameterValue(TEXT("BaseColor"), CurCloudCol + FLinearColor(0.5f, 0.6f, 0.8f) * StormLightningFlash);
	}

	if (CachedSun.IsValid())
	{
		CachedSun->SetActorRotation(CurSunRot);
		if (UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(CachedSun->GetLightComponent()))
		{
			DLC->SetLightColor(CurSunCol);
			DLC->SetIntensity(CurSunIntensity + StormLightningFlash * 18.0f);
		}
	}
	if (CachedFog.IsValid() && CachedFog->GetComponent())
	{
		CachedFog->GetComponent()->SetFogInscatteringColor(CurFogCol);
		CachedFog->GetComponent()->SetFogDensity(CurFogDensity);
	}

	// Recycle Seamless Scrolling Terrain/Ocean Corridor Tiles
	for (UStaticMeshComponent* Tile : TerrainTiles)
	{
		if (!Tile) continue;
		FVector Loc = Tile->GetComponentLocation();
		while (Loc.X < JetPos.X - TerrainTileLengthCm * 1.5f)
		{
			Loc.X += TerrainTileLengthCm * TerrainTiles.Num();
		}
		Loc.Z = JetPos.Z + kSeaFloorOffsetZ;
		Tile->SetWorldLocation(Loc);
	}

	// Recycle Soft Translucent 3D Cloud Banks
	for (int32 i = 0; i < CloudClusters.Num(); ++i)
	{
		UStaticMeshComponent* Cloud = CloudClusters[i];
		if (!Cloud) continue;
		if (Cloud->GetComponentLocation().X < JetPos.X - 4200.0f)
		{
			RecycleCloudComp(Cloud, JetPos.X + FMath::FRandRange(58000.0f, 74000.0f), JetPos.Z, i);
		}
	}

	// Recycle Grounded Flank Mountain Massifs
	for (FLandmarkSlot& Slot : Landmarks)
	{
		if (!Slot.PrimaryMesh) continue;
		if (Slot.PrimaryMesh->GetComponentLocation().X < JetPos.X - 6500.0f)
		{
			NextLandmarkSpawnX = FMath::Max(NextLandmarkSpawnX, JetPos.X + 64000.0f) + FMath::FRandRange(3400.0f, 5200.0f);
			RecycleLandmarkSlot(Slot, NextLandmarkSpawnX, JetPos.Z);
		}
	}
}
