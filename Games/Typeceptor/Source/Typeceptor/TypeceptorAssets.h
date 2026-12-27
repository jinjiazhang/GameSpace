#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UMaterialInterface;
class USoundWave;

/**
 * Central Preloaded Asset Cache so ZERO synchronous LoadObject disk lookups ever run during missile firing or explosions!
 */
struct TYPECEPTOR_API FTypeceptorAssetCache
{
	UStaticMesh* PlayerJetMesh = nullptr;
	UStaticMesh* MissileMesh = nullptr;
	UStaticMesh* EnemyInterceptorMesh = nullptr;
	UStaticMesh* SwarmDroneMesh = nullptr;
	UStaticMesh* HeavyGunshipMesh = nullptr;
	UStaticMesh* EWJammerMesh = nullptr;
	UStaticMesh* BossHullMesh = nullptr;
	UStaticMesh* BossEngineMesh = nullptr;
	UStaticMesh* BossRadarMesh = nullptr;
	UStaticMesh* BossMissileBayMesh = nullptr;

	UStaticMesh* AfterburnerConeMesh = nullptr;
	UStaticMesh* SonicBoomConeMesh = nullptr;
	UStaticMesh* ShieldSphereMesh = nullptr;
	UStaticMesh* DebrisMeshA = nullptr;
	UStaticMesh* DebrisMeshB = nullptr;

	UStaticMesh* EnvTerrainTileMesh = nullptr;
	UStaticMesh* EnvIslandRockMesh = nullptr;
	UStaticMesh* EnvIslandCapMesh = nullptr;
	UStaticMesh* EnvCanyonArchMesh = nullptr;
	UStaticMesh* EnvCloudClusterMesh = nullptr;
	UStaticMesh* EnvSkyPylonBodyMesh = nullptr;
	UStaticMesh* EnvSkyPylonRingMesh = nullptr;

	UMaterialInterface* MatEnvDynamicBiome = nullptr;
	UMaterialInterface* MatAfterburnerCyan = nullptr;
	UMaterialInterface* MatAfterburnerRed = nullptr;
	UMaterialInterface* MatShieldCyan = nullptr;
	UMaterialInterface* MatShieldAmber = nullptr;
	UMaterialInterface* MatExplosionCore = nullptr;
	UMaterialInterface* MatShockwave = nullptr;
	UMaterialInterface* MatEmissiveRed = nullptr;
	UMaterialInterface* MatEmissiveAmber = nullptr;

	USoundWave* SfxKeyClick = nullptr;
	USoundWave* SfxRadarLock = nullptr;
	USoundWave* SfxLockFail = nullptr;
	USoundWave* SfxMissileLaunch = nullptr;
	USoundWave* SfxExplosion = nullptr;
	USoundWave* SfxMissileAlert = nullptr;
	USoundWave* SfxFlareSalvo = nullptr;
	USoundWave* SfxUpgrade = nullptr;

	bool bLoaded = false;

	static const FTypeceptorAssetCache& Get();
	static void PreloadAll();
};
