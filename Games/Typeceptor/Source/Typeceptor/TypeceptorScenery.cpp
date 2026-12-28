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
	constexpr int32 kNumTerrainTiles = 5;
	// Position in metres relative to the camera corridor, width, height, atlas row.
	struct FBank { float X, Y, Z, Width, Height; int32 Row; bool bCeiling = false; };
	constexpr FBank SkyBanks[] = {
		{1210, -601, 213, 915, 508, 0},
		{1570, -230, 131, 956, 381, 3},
		{1080,  488, 186, 850, 451, 1},
		{1340,  -94, 602, 1450, 591, 2, true},
		{1940,  340,  87,  812, 269, 2}
	};
	constexpr int32 NumSkyBanks = UE_ARRAY_COUNT(SkyBanks);
	constexpr int32 kNumCloudClusters = NumSkyBanks + 10;
	constexpr int32 kNumMountainMassifs = 24;
	constexpr float kTerrainTileScaleX = 1.02f;
	constexpr float kTerrainTileScaleY = 1.12f;
	constexpr float kTerrainTileScaleZ = 0.64f;
	constexpr float kSeaFloorOffsetZ   = -13400.0f;

	FLinearColor GCurPeakCol(0.55f, 0.60f, 0.66f, 1.0f);
	FLinearColor GTgtPeakCol(0.55f, 0.60f, 0.66f, 1.0f);
	// BiomeWeights: R = CoastalForest, G = AlpineSnow, B = DesertSandstone, A = AmbientTintMul
	FLinearColor GCurBiomeWeights(1.0f, 0.0f, 0.0f, 1.0f);
	FLinearColor GTgtBiomeWeights(1.0f, 0.0f, 0.0f, 1.0f);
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
		if (TActorIterator<ADirectionalLight> It(World); It) { CachedSun = *It; }
		if (TActorIterator<ASkyLight> It(World); It) { CachedSkyLight = *It; }
		if (TActorIterator<AExponentialHeightFog> It(World); It) { CachedFog = *It; }
		if (TActorIterator<AVolumetricCloud> It(World); It) { CachedVolCloud = *It; }
	}

	if (Assets.MatEnvDynamicBiome)
	{
		MidTerrain  = UMaterialInstanceDynamic::Create(Assets.MatEnvDynamicBiome, this);
		MidRockMain = UMaterialInstanceDynamic::Create(Assets.MatEnvDynamicBiome, this);
		MidRockMain->SetScalarParameterValue(TEXT("ReliefStrength"), 0.0f);
	}
	UMaterialInterface* OceanBaseMat = Assets.MatEnvRealisticOcean ? Assets.MatEnvRealisticOcean : Assets.MatEnvDynamicBiome;
	if (OceanBaseMat)
	{
		MidAccentTop = UMaterialInstanceDynamic::Create(OceanBaseMat, this);
	}
	UMaterialInterface* CloudBaseMat = Assets.MatEnvRealisticCloud ? Assets.MatEnvRealisticCloud : Assets.MatEnvDynamicBiome;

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
	// The terrain heightfield and shelf depth repeat exactly at the X boundary.
	TerrainTileLengthCm *= kTerrainTileScaleX;

	APawn* Jet = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector BaseJetPos = Jet ? Jet->GetActorLocation() : FVector(0.0f, 0.0f, 180000.0f);

	auto MakeEnvComp = [&](const FString& Name, UStaticMesh* Mesh, UMaterialInterface* Mat) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, *Name);
		Comp->PrimaryComponentTick.bCanEverTick = false;
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(GetWorld()->GetFeatureLevel() >= ERHIFeatureLevel::SM5 && Mesh != Assets.EnvCloudClusterMesh);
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

	// Periodic 1.32 km coastal sections share their border vertices.
	if (Assets.EnvTerrainTileMesh)
	{
		const FRotator TileRot = bRotateTerrain90 ? FRotator(0.0f, 90.0f, 0.0f) : FRotator::ZeroRotator;
		for (int32 i = 0; i < kNumTerrainTiles; ++i)
		{
			UStaticMeshComponent* Tile = MakeEnvComp(FString::Printf(TEXT("TerrainTile_%d"), i), Assets.EnvTerrainTileMesh, MidTerrain);
			const TArray<FName> SlotNames = Tile->GetMaterialSlotNames();
			for (int32 SlotIdx = 0; SlotIdx < SlotNames.Num(); ++SlotIdx)
			{
				const FString SlotName = SlotNames[SlotIdx].ToString();
				if (SlotName.Contains(TEXT("Pines")))
				{
					if (!MidPines)
					{
						MidPines = UMaterialInstanceDynamic::Create(Assets.EnvTerrainTileMesh->GetMaterial(SlotIdx), this);
					}
					Tile->SetMaterial(SlotIdx, MidPines);
					continue;
				}
				const bool bIsOceanSlot = SlotName.Contains(TEXT("Ocean"));
				Tile->SetMaterial(SlotIdx, (bIsOceanSlot && MidAccentTop) ? MidAccentTop.Get() : MidTerrain.Get());
			}
			const float TileX = BaseJetPos.X + (i - 1) * TerrainTileLengthCm;
			Tile->SetWorldLocationAndRotation(FVector(TileX, 0.0f, BaseJetPos.Z + kSeaFloorOffsetZ), TileRot);
			Tile->SetWorldScale3D(FVector(kTerrainTileScaleX, kTerrainTileScaleY, kTerrainTileScaleZ));
			TerrainTiles.Add(Tile);
		}
	}

	// Bring UE5's Physical VolumetricCloud Deck & Aerial-Perspective Valley Fog into the active 1.8km Flight Corridor!
	if (CachedVolCloud.IsValid())
	{
		if (UVolumetricCloudComponent* VCC = CachedVolCloud->FindComponentByClass<UVolumetricCloudComponent>())
		{
			VCC->SetLayerBottomAltitude(2.36f);
			VCC->SetLayerHeight(3.12f);
		}
	}
	if (CachedFog.IsValid() && CachedFog->GetComponent())
	{
		CachedFog->SetActorLocation(FVector(0.0f, 0.0f, BaseJetPos.Z + kSeaFloorOffsetZ + 400.0f));
		CachedFog->GetComponent()->SetFogHeightFalloff(0.035f);
		CachedFog->GetComponent()->SetStartDistance(7800.0f);
	}

	// Keep low mist below approaching targets.
	if (Assets.EnvCloudClusterMesh && CloudBaseMat)
	{
		for (int32 i = 0; i < kNumCloudClusters; ++i)
		{
			UMaterialInstanceDynamic* MidCloud = UMaterialInstanceDynamic::Create(CloudBaseMat, this);
			CloudMaterials.Add(MidCloud);
			const bool bDistant = i < NumSkyBanks;
			const int32 Row = bDistant ? SkyBanks[i].Row : i % 4;
			MidCloud->SetScalarParameterValue(TEXT("BankRow"), Row * 0.25f);
			const float Opacity = bDistant ? FMath::Clamp(1.57f - SkyBanks[i].X / 2000.f, 0.5f, 0.95f) : 0.16f;
			MidCloud->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			UStaticMeshComponent* Cloud = MakeEnvComp(FString::Printf(TEXT("CloudCluster_%d"), i), Assets.EnvCloudClusterMesh, MidCloud);
			if (bDistant)
			{
				const FBank& Bank = SkyBanks[i];
				Cloud->SetWorldScale3D(FVector(Bank.Width / 100.f, Bank.Width / 100.f, Bank.Height / 50.f));
				Cloud->SetTranslucentSortPriority(-FMath::RoundToInt(Bank.X));
				Cloud->SetWorldLocation(BaseJetPos + FVector(Bank.X, Bank.Y, Bank.Z) * 100.0);
			}
			else
			{
				const float SpawnX = BaseJetPos.X + FMath::FRandRange(-2000.0f, 68000.0f);
				RecycleCloudComp(Cloud, SpawnX, BaseJetPos.Z, i);
			}
			CloudClusters.Add(Cloud);
		}
	}

	// Stagger the mountain silhouettes beyond the immediate shoreline.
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
			NextLandmarkSpawnX += 7100.0f;
			Landmarks.Add(Slot);
		}
	}

	TransitionToWaveBiome(1, true);
}

void ATypeceptorSkyScenery::RecycleCloudComp(UStaticMeshComponent* CloudComp, float SpawnWorldX, float BaseAltitudeZ, int32 Index)
{
	if (!CloudComp) return;

	const float Side = Index % 2 ? 1.f : -1.f;
	const float WorldY = Side * FMath::FRandRange(24500.f, 53000.f);
	const float WorldZ = BaseAltitudeZ + FMath::FRandRange(-6600.f, 2300.f);
	const float Width = FMath::FRandRange(1.31f, 2.47f);
	CloudComp->SetWorldLocationAndRotation(FVector(SpawnWorldX, WorldY, WorldZ), FRotator::ZeroRotator);
	CloudComp->SetWorldScale3D(FVector(Width, Width, Width * FMath::FRandRange(0.36f, 0.69f)));
}

void ATypeceptorSkyScenery::RecycleLandmarkSlot(FLandmarkSlot& Slot, float SpawnWorldX, float BaseAltitudeZ)
{
	if (!Slot.PrimaryMesh) return;

	// Realistic distant high-relief eroded mountain massifs along outer horizons!
	const float SideSign = (FMath::FRand() >= 0.5f) ? 1.0f : -1.0f;
	const float FlankY = SideSign * FMath::FRandRange(39500.0f, 90000.0f);
	const float ScaleXY = FMath::FRandRange(1.37f, 2.08f);
	const float ScaleZ = FMath::FRandRange(0.77f, 1.56f);
	Slot.BaseZOffset = kSeaFloorOffsetZ + 120.0f;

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
	case 0: // 1. 东海碧波 (Photorealistic Lush Coastal Pine Forest + Granite Cliffs + Deep Rippling Pacific Sea)
		TgtTerrainCol    = FLinearColor(0.005f, 0.042f, 0.072f, 1.0f);
		TgtTerrainEmis   = FLinearColor(0.0f, 0.004f, 0.010f, 1.0f);
		TgtTerrainRough  = 0.21f;
		TgtRockCol       = FLinearColor(0.70f, 0.86f, 0.79f, 1.0f);
		GTgtPeakCol      = FLinearColor(0.82f, 0.85f, 0.84f, 1.0f);
		GTgtBiomeWeights = FLinearColor(1.0f, 0.0f, 0.0f, 0.92f);
		TgtRockMetal     = 0.02f;
		TgtCloudCol      = FLinearColor(0.77f, 0.84f, 0.94f, 1.0f);
		TgtSunCol        = FLinearColor(1.00f, 0.79f, 0.59f, 1.0f);
		TgtSunRot        = FRotator(-20.0f, -114.0f, 0.0f);
		TgtSunIntensity  = 11.2f;
		TgtFogCol        = FLinearColor(0.21f, 0.38f, 0.58f, 1.0f);
		TgtFogDensity    = 0.0022f;
		break;

	case 1: // 2. 昆仑雪岭 (Photorealistic Himalayan Wind-Swept Snowpack + Fractured Dark Granite Cliffs + Glacial River)
		TgtTerrainCol    = FLinearColor(0.028f, 0.115f, 0.185f, 1.0f);
		TgtTerrainEmis   = FLinearColor(0.003f, 0.008f, 0.014f, 1.0f);
		TgtTerrainRough  = 0.14f;
		TgtRockCol       = FLinearColor(0.82f, 0.86f, 0.92f, 1.0f);
		GTgtPeakCol      = FLinearColor(0.95f, 0.97f, 1.00f, 1.0f);
		GTgtBiomeWeights = FLinearColor(0.0f, 1.0f, 0.0f, 0.96f);
		TgtRockMetal     = 0.03f;
		TgtCloudCol      = FLinearColor(0.94f, 0.97f, 1.00f, 1.0f);
		TgtSunCol        = FLinearColor(0.96f, 0.98f, 1.00f, 1.0f);
		TgtSunRot        = FRotator(-31.0f, -52.0f, 0.0f);
		TgtSunIntensity  = 11.5f;
		TgtFogCol        = FLinearColor(0.32f, 0.52f, 0.78f, 1.0f);
		TgtFogDensity    = 0.0025f;
		break;

	case 2: // 3. 大漠落日 (Photorealistic Northwest Gobi Red-Ochre Sandstone Canyons & Golden-Hour River)
		TgtTerrainCol    = FLinearColor(0.11f, 0.075f, 0.045f, 1.0f);
		TgtTerrainEmis   = FLinearColor(0.008f, 0.003f, 0.001f, 1.0f);
		TgtTerrainRough  = 0.20f;
		TgtRockCol       = FLinearColor(0.95f, 0.88f, 0.82f, 1.0f);
		GTgtPeakCol      = FLinearColor(1.00f, 0.86f, 0.72f, 1.0f);
		GTgtBiomeWeights = FLinearColor(0.0f, 0.0f, 1.0f, 0.94f);
		TgtRockMetal     = 0.02f;
		TgtCloudCol      = FLinearColor(0.96f, 0.70f, 0.48f, 1.0f);
		TgtSunCol        = FLinearColor(1.00f, 0.64f, 0.34f, 1.0f);
		TgtSunRot        = FRotator(-12.5f, -22.0f, 0.0f);
		TgtSunIntensity  = 10.4f;
		TgtFogCol        = FLinearColor(0.52f, 0.34f, 0.21f, 1.0f);
		TgtFogDensity    = 0.0068f;
		break;

	case 3: // 4. 破晓云海 (Realistic Pre-Dawn High-Altitude Sea Strait & Mist-Wrapped Mountain Ridges)
		TgtTerrainCol    = FLinearColor(0.012f, 0.028f, 0.062f, 1.0f);
		TgtTerrainEmis   = FLinearColor(0.002f, 0.005f, 0.012f, 1.0f);
		TgtTerrainRough  = 0.12f;
		TgtRockCol       = FLinearColor(0.42f, 0.48f, 0.60f, 1.0f);
		GTgtPeakCol      = FLinearColor(0.55f, 0.64f, 0.78f, 1.0f);
		GTgtBiomeWeights = FLinearColor(0.45f, 0.35f, 0.0f, 0.48f);
		TgtRockMetal     = 0.04f;
		TgtCloudCol      = FLinearColor(0.46f, 0.54f, 0.68f, 1.0f);
		TgtSunCol        = FLinearColor(0.72f, 0.82f, 1.00f, 1.0f);
		TgtSunRot        = FRotator(-15.0f, 34.0f, 0.0f);
		TgtSunIntensity  = 6.4f;
		TgtFogCol        = FLinearColor(0.11f, 0.17f, 0.28f, 1.0f);
		TgtFogDensity    = 0.0075f;
		break;

	default: // 5. 雷暴锋面 (Storm-Tossed Dark Ocean, Wet Basalt Cliffs & Sheet Lightning!)
		TgtTerrainCol    = FLinearColor(0.012f, 0.024f, 0.038f, 1.0f);
		TgtTerrainEmis   = FLinearColor(0.0f, 0.003f, 0.006f, 1.0f);
		TgtTerrainRough  = 0.13f;
		TgtRockCol       = FLinearColor(0.38f, 0.42f, 0.46f, 1.0f);
		GTgtPeakCol      = FLinearColor(0.48f, 0.52f, 0.58f, 1.0f);
		GTgtBiomeWeights = FLinearColor(0.55f, 0.08f, 0.0f, 0.42f);
		TgtRockMetal     = 0.06f;
		TgtCloudCol      = FLinearColor(0.24f, 0.27f, 0.32f, 1.0f);
		TgtSunCol        = FLinearColor(0.68f, 0.76f, 0.90f, 1.0f);
		TgtSunRot        = FRotator(-24.0f, 22.0f, 0.0f);
		TgtSunIntensity  = 5.4f;
		TgtFogCol        = FLinearColor(0.10f, 0.13f, 0.18f, 1.0f);
		TgtFogDensity    = 0.0092f;
		break;
	}

	if (bInstant)
	{
		CurTerrainCol    = TgtTerrainCol;
		CurTerrainEmis   = TgtTerrainEmis;
		CurTerrainRough  = TgtTerrainRough;
		CurRockCol       = TgtRockCol;
		GCurPeakCol      = GTgtPeakCol;
		GCurBiomeWeights = GTgtBiomeWeights;
		CurRockMetal     = TgtRockMetal;
		CurCloudCol      = TgtCloudCol;
		CurSunCol        = TgtSunCol;
		CurSunRot        = TgtSunRot;
		CurSunIntensity  = TgtSunIntensity;
		CurFogCol        = TgtFogCol;
		CurFogDensity    = TgtFogDensity;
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
	CurRockCol       = FMath::CInterpTo(CurRockCol, TgtRockCol, Dt, LerpSpd);
	GCurPeakCol      = FMath::CInterpTo(GCurPeakCol, GTgtPeakCol, Dt, LerpSpd);
	GCurBiomeWeights = FMath::CInterpTo(GCurBiomeWeights, GTgtBiomeWeights, Dt, LerpSpd);
	CurRockMetal     = FMath::FInterpTo(CurRockMetal, TgtRockMetal, Dt, LerpSpd);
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

	const float SeaSurfaceZ = JetPos.Z + kSeaFloorOffsetZ + 20.0f;
	if (MidPines)
	{
		MidPines->SetVectorParameterValue(TEXT("BiomeWeights"), GCurBiomeWeights);
	}
	if (MidTerrain)
	{
		MidTerrain->SetVectorParameterValue(TEXT("BaseColor"), CurTerrainCol);
		MidTerrain->SetVectorParameterValue(TEXT("RockColor"), CurRockCol);
		MidTerrain->SetVectorParameterValue(TEXT("PeakColor"), GCurPeakCol);
		MidTerrain->SetVectorParameterValue(TEXT("BiomeWeights"), GCurBiomeWeights);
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
		MidRockMain->SetVectorParameterValue(TEXT("BiomeWeights"), GCurBiomeWeights);
		MidRockMain->SetScalarParameterValue(TEXT("Roughness"), CurTerrainRough);
		MidRockMain->SetScalarParameterValue(TEXT("Metallic"), CurRockMetal);
		MidRockMain->SetScalarParameterValue(TEXT("SeaLevelZ"), SeaSurfaceZ);
	}
	if (MidAccentTop)
	{
		MidAccentTop->SetVectorParameterValue(TEXT("WaterDeepColor"), CurTerrainCol);
		MidAccentTop->SetVectorParameterValue(TEXT("WaterCrestColor"), CurTerrainCol * 2.1f + FLinearColor(0.02f, 0.08f, 0.12f, 0.0f));
		MidAccentTop->SetScalarParameterValue(TEXT("Roughness"), CurTerrainRough);
	}
	for (UMaterialInstanceDynamic* MidCloud : CloudMaterials)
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
		CachedFog->GetComponent()->SetFogDensity(0.0031f + CurFogDensity * 1.18f);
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

	// The low-light biomes share a lowering ceiling. The interpolated ambient
	// weight also keeps the cloud transition continuous across a wave change.
	const float Overcast = FMath::SmoothStep(0.42f, 0.88f, 1.30f - GCurBiomeWeights.A);
	for (int32 i = 0; i < CloudClusters.Num(); ++i)
	{
		UStaticMeshComponent* Cloud = CloudClusters[i];
		if (!Cloud) continue;
		// Keep the distant deck continuous as the foreground banks pass the aircraft.
		if (i < NumSkyBanks)
		{
			const FBank& Bank = SkyBanks[i];
			const float Drift = 68.f * FMath::Sin(ElapsedTime * 0.031f + i);
			float Altitude = Bank.Z;
			if (Bank.bCeiling)
			{
				Altitude -= 305.f * Overcast;
				const float Width = Bank.Width * (1.f + 0.56f * Overcast);
				const float Height = Bank.Height * (1.f + 0.49f * Overcast);
				Cloud->SetWorldScale3D(FVector(Width / 100.f, Width / 100.f, Height / 50.f));
			}
			Cloud->SetWorldLocation(FVector(JetPos.X + Bank.X * 100.f, (Bank.Y + Drift) * 100.f, JetPos.Z + Altitude * 100.f));
			continue;
		}
		if (Cloud->GetComponentLocation().X < JetPos.X - 4200.0f)
		{
			RecycleCloudComp(Cloud, JetPos.X + FMath::FRandRange(58000.0f, 74000.0f), JetPos.Z, i);
		}
	}

	// Recycle Grounded Flank Mountain Massifs
	for (FLandmarkSlot& Slot : Landmarks)
	{
		if (!Slot.PrimaryMesh) continue;
		if (Slot.PrimaryMesh->GetComponentLocation().X < JetPos.X - 34000.0f)
		{
			NextLandmarkSpawnX = FMath::Max(NextLandmarkSpawnX, JetPos.X + 127000.0f) + FMath::FRandRange(5250.0f, 7450.0f);
			RecycleLandmarkSlot(Slot, NextLandmarkSpawnX, JetPos.Z);
		}
	}
}
