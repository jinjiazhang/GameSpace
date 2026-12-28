#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TypeceptorScenery.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class AVolumetricCloud;

/**
 * Pooled 3D Scrolling Sky-Corridor & 5-Theme Dynamic Biome Director!
 * Recycles world-space 3D mountain/ocean tiles, floating islands, fly-through canyon arches,
 * futuristic beacon pylons, and 3D cumulus cloud clusters around the player fighter jet
 * with ZERO runtime SpawnActor or LoadObject hitches!
 */
UCLASS()
class TYPECEPTOR_API ATypeceptorSkyScenery : public AActor
{
	GENERATED_BODY()

public:
	ATypeceptorSkyScenery();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Transitions lighting, fog, clouds, terrain, and 3D landmarks to the stage's biome theme! */
	void TransitionToWaveBiome(int32 WaveNumber, bool bInstant = false);

	/** Returns localized Chinese stage biome title for HUD & stage-entry banners (e.g. "碧海浮岛"). */
	static FString GetBiomeNameForWave(int32 WaveNumber);

	/** Returns localized Chinese stage biome subtitle. */
	static FString GetBiomeSubtitleForWave(int32 WaveNumber);

private:
	struct FLandmarkSlot
	{
		TObjectPtr<UStaticMeshComponent> PrimaryMesh;
		TObjectPtr<UStaticMeshComponent> SecondaryMesh;
		int32 Kind = 0; // 0 = FloatingIsland, 1 = SkyPylon, 2 = CanyonArch
		float BaseZOffset = 0.0f;
		float BobPhase = 0.0f;
	};

	void RecycleLandmarkSlot(FLandmarkSlot& Slot, float SpawnWorldX, float BaseAltitudeZ);
	void RecycleCloudComp(UStaticMeshComponent* CloudComp, float SpawnWorldX, float BaseAltitudeZ, int32 Index);

	UPROPERTY()
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TerrainTiles;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CloudClusters;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> AllLandmarkComponents;

	TArray<FLandmarkSlot> Landmarks;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MidTerrain;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MidPines;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MidRockMain;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MidAccentTop;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> CloudMaterials;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MidGlowRing;

	TWeakObjectPtr<ADirectionalLight> CachedSun;
	TWeakObjectPtr<ASkyLight> CachedSkyLight;
	TWeakObjectPtr<AExponentialHeightFog> CachedFog;
	TWeakObjectPtr<AVolumetricCloud> CachedVolCloud;

	int32 CurrentBiomeIndex = 0;
	float TerrainTileLengthCm = 8000.0f;
	bool bRotateTerrain90 = false;

	// Current & target interpolated biome palette
	FLinearColor CurTerrainCol, TgtTerrainCol;
	FLinearColor CurTerrainEmis, TgtTerrainEmis;
	float CurTerrainRough = 0.4f, TgtTerrainRough = 0.4f;

	FLinearColor CurRockCol, TgtRockCol;
	float CurRockMetal = 0.1f, TgtRockMetal = 0.1f;

	FLinearColor CurCapCol, TgtCapCol;
	FLinearColor CurCapEmis, TgtCapEmis;

	FLinearColor CurCloudCol, TgtCloudCol;
	FLinearColor CurCloudEmis, TgtCloudEmis;

	FLinearColor CurRingEmis, TgtRingEmis;

	FLinearColor CurSunCol, TgtSunCol;
	FRotator CurSunRot, TgtSunRot;
	float CurSunIntensity = 12.0f, TgtSunIntensity = 12.0f;
	FLinearColor CurFogCol, TgtFogCol;
	float CurFogDensity = 0.004f, TgtFogDensity = 0.004f;

	float NextLandmarkSpawnX = 0.0f;
	float NextArchSpawnX = 9000.0f;
	float StormLightningTimer = 3.5f;
	float StormLightningFlash = 0.0f;
	float ElapsedTime = 0.0f;
};
