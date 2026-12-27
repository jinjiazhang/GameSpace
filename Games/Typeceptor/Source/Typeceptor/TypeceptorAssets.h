#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UMaterialInterface;
class USoundWave;

/**
 * Central Preloaded Realistic Asset Cache so ZERO synchronous LoadObject disk lookups ever run during missile firing or explosions!
 */
struct TYPECEPTOR_API FTypeceptorAssetCache
{
	UStaticMesh* PlayerJetMesh = nullptr;        // Chengdu J-20 Mighty Dragon (歼-20)
	UStaticMesh* MissileMesh = nullptr;          // PL-15 Long-Range AAM (霹雳-15)
	UStaticMesh* EnemyInterceptorMesh = nullptr; // F-22A Raptor (猛禽)
	UStaticMesh* EnemySu57Mesh = nullptr;        // Sukhoi Su-57 Felon (苏-57)
	UStaticMesh* SwarmDroneMesh = nullptr;       // F-16C Fighting Falcon (战隼)
	UStaticMesh* HeavyGunshipMesh = nullptr;     // F-15EX Eagle II (重型鹰II)
	UStaticMesh* EWJammerMesh = nullptr;         // E-2D Advanced Hawkeye AWACS (鹰眼预警机)
	UStaticMesh* BossHullMesh = nullptr;         // B-2A Spirit Stealth Bomber (B-2 幽灵)
	UStaticMesh* BossEngineMesh = nullptr;
	UStaticMesh* BossRadarMesh = nullptr;
	UStaticMesh* BossMissileBayMesh = nullptr;

	UStaticMesh* AfterburnerConeMesh = nullptr;
	UStaticMesh* SonicBoomConeMesh = nullptr;
	UStaticMesh* ShieldSphereMesh = nullptr;
	UStaticMesh* ExplosionCardMesh = nullptr;
	UStaticMesh* DebrisMeshA = nullptr;
	UStaticMesh* DebrisMeshB = nullptr;

	UStaticMesh* EnvTerrainTileMesh = nullptr;
	UStaticMesh* EnvIslandRockMesh = nullptr;    // Realistic Eroded Mountain Massif Peak
	UStaticMesh* EnvIslandCapMesh = nullptr;
	UStaticMesh* EnvCanyonArchMesh = nullptr;
	UStaticMesh* EnvCloudClusterMesh = nullptr;  // Smooth Organic 3D Cloud Bank
	UStaticMesh* EnvSkyPylonBodyMesh = nullptr;
	UStaticMesh* EnvSkyPylonRingMesh = nullptr;

	UMaterialInterface* MatEnvDynamicBiome = nullptr;
	UMaterialInterface* MatEnvRealisticOcean = nullptr;
	UMaterialInterface* MatEnvRealisticCloud = nullptr;
	UMaterialInterface* MatAfterburnerCyan = nullptr;
	UMaterialInterface* MatAfterburnerRed = nullptr;
	UMaterialInterface* MatMissileSmoke = nullptr;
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

	int32 LoadedRevision = 0;

	static const FTypeceptorAssetCache& Get();
	static void PreloadAll();
};
