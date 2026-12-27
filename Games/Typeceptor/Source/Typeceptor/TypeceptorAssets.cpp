#include "TypeceptorAssets.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWave.h"

namespace
{
	FTypeceptorAssetCache GCache;
}

const FTypeceptorAssetCache& FTypeceptorAssetCache::Get()
{
	if (!GCache.bLoaded || !GCache.EnvTerrainTileMesh || !GCache.MatEnvDynamicBiome)
	{
		PreloadAll();
	}
	return GCache;
}

void FTypeceptorAssetCache::PreloadAll()
{
	GCache.bLoaded = true;

	GCache.PlayerJetMesh        = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_PlayerJet_Typeceptor.SM_PlayerJet_Typeceptor"));
	GCache.MissileMesh          = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_Missile_FoxTwo.SM_Missile_FoxTwo"));
	GCache.EnemyInterceptorMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_Enemy_Interceptor.SM_Enemy_Interceptor"));
	GCache.SwarmDroneMesh       = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_Enemy_SwarmDrone.SM_Enemy_SwarmDrone"));
	GCache.HeavyGunshipMesh     = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_Enemy_HeavyGunship.SM_Enemy_HeavyGunship"));
	GCache.EWJammerMesh         = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_Enemy_EWJammer.SM_Enemy_EWJammer"));
	GCache.BossHullMesh         = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_Boss_ArsenalHull.SM_Boss_ArsenalHull"));
	GCache.BossEngineMesh       = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_BossPart_EnginePod.SM_BossPart_EnginePod"));
	GCache.BossRadarMesh        = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_BossPart_RadarTower.SM_BossPart_RadarTower"));
	GCache.BossMissileBayMesh   = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_BossPart_MissileBay.SM_BossPart_MissileBay"));

	GCache.AfterburnerConeMesh  = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_AfterburnerCone.SM_VFX_AfterburnerCone"));
	GCache.SonicBoomConeMesh    = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_SonicBoomCone.SM_VFX_SonicBoomCone"));
	GCache.ShieldSphereMesh     = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_ShieldHexSphere.SM_VFX_ShieldHexSphere"));
	GCache.DebrisMeshA          = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_DebrisChunk_A.SM_VFX_DebrisChunk_A"));
	GCache.DebrisMeshB          = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_DebrisChunk_B.SM_VFX_DebrisChunk_B"));

	GCache.EnvTerrainTileMesh   = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Environment/SM_Env_TerrainTile.SM_Env_TerrainTile"));
	GCache.EnvIslandRockMesh    = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Environment/SM_Env_FloatingIsland_Rock.SM_Env_FloatingIsland_Rock"));
	GCache.EnvIslandCapMesh     = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Environment/SM_Env_FloatingIsland_Cap.SM_Env_FloatingIsland_Cap"));
	GCache.EnvCanyonArchMesh    = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Environment/SM_Env_CanyonArch.SM_Env_CanyonArch"));
	GCache.EnvCloudClusterMesh  = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Environment/SM_Env_CloudCluster.SM_Env_CloudCluster"));
	GCache.EnvSkyPylonBodyMesh  = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Environment/SM_Env_SkyPylon_Body.SM_Env_SkyPylon_Body"));
	GCache.EnvSkyPylonRingMesh  = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Environment/SM_Env_SkyPylon_Ring.SM_Env_SkyPylon_Ring"));

	GCache.MatEnvDynamicBiome   = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_Env_DynamicBiome.M_Env_DynamicBiome"));

	GCache.MatEmissiveRed       = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Red.M_Emissive_Red"));
	GCache.MatEmissiveAmber     = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_Emissive_Amber.M_Emissive_Amber"));
	if (!GCache.MatEmissiveAmber) GCache.MatEmissiveAmber = GCache.MatEmissiveRed;

	GCache.MatAfterburnerCyan   = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_AfterburnerCyan.M_VFX_AfterburnerCyan"));
	if (!GCache.MatAfterburnerCyan)
	{
		GCache.MatAfterburnerCyan = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Cyan.M_Emissive_Cyan"));
	}
	GCache.MatAfterburnerRed    = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_AfterburnerRed.M_VFX_AfterburnerRed"));
	if (!GCache.MatAfterburnerRed) GCache.MatAfterburnerRed = GCache.MatEmissiveRed;

	GCache.MatShieldCyan        = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_ShieldCyan.M_VFX_ShieldCyan"));
	GCache.MatShieldAmber       = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_ShieldAmber.M_VFX_ShieldAmber"));
	GCache.MatExplosionCore     = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_ExplosionCore.M_VFX_ExplosionCore"));
	if (!GCache.MatExplosionCore) GCache.MatExplosionCore = GCache.MatEmissiveRed;
	GCache.MatShockwave         = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_Shockwave.M_VFX_Shockwave"));

	GCache.SfxKeyClick          = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_KeyClick.SFX_KeyClick"));
	GCache.SfxRadarLock         = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_RadarLockTone.SFX_RadarLockTone"));
	GCache.SfxLockFail          = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_LockFail.SFX_LockFail"));
	GCache.SfxMissileLaunch     = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_MissileLaunch.SFX_MissileLaunch"));
	GCache.SfxExplosion         = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_ExplosionAirburst.SFX_ExplosionAirburst"));
	GCache.SfxMissileAlert      = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_MissileAlertBeep.SFX_MissileAlertBeep"));
	GCache.SfxFlareSalvo        = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_FlareSalvo.SFX_FlareSalvo"));
	GCache.SfxUpgrade           = LoadObject<USoundWave>(nullptr, TEXT("/Game/Typeceptor/Audio/SFX_TacticalUpgrade.SFX_TacticalUpgrade"));

	// Keep all cached UObjects rooted against Garbage Collection across map transitions!
	auto RootIfValid = [](UObject* Obj)
	{
		if (Obj && !Obj->IsRooted())
		{
			Obj->AddToRoot();
		}
	};
	RootIfValid(GCache.PlayerJetMesh);
	RootIfValid(GCache.MissileMesh);
	RootIfValid(GCache.EnemyInterceptorMesh);
	RootIfValid(GCache.SwarmDroneMesh);
	RootIfValid(GCache.HeavyGunshipMesh);
	RootIfValid(GCache.EWJammerMesh);
	RootIfValid(GCache.BossHullMesh);
	RootIfValid(GCache.BossEngineMesh);
	RootIfValid(GCache.BossRadarMesh);
	RootIfValid(GCache.BossMissileBayMesh);
	RootIfValid(GCache.AfterburnerConeMesh);
	RootIfValid(GCache.SonicBoomConeMesh);
	RootIfValid(GCache.ShieldSphereMesh);
	RootIfValid(GCache.DebrisMeshA);
	RootIfValid(GCache.DebrisMeshB);
	RootIfValid(GCache.EnvTerrainTileMesh);
	RootIfValid(GCache.EnvIslandRockMesh);
	RootIfValid(GCache.EnvIslandCapMesh);
	RootIfValid(GCache.EnvCanyonArchMesh);
	RootIfValid(GCache.EnvCloudClusterMesh);
	RootIfValid(GCache.EnvSkyPylonBodyMesh);
	RootIfValid(GCache.EnvSkyPylonRingMesh);
	RootIfValid(GCache.MatEnvDynamicBiome);
	RootIfValid(GCache.MatAfterburnerCyan);
	RootIfValid(GCache.MatAfterburnerRed);
	RootIfValid(GCache.MatShieldCyan);
	RootIfValid(GCache.MatShieldAmber);
	RootIfValid(GCache.MatExplosionCore);
	RootIfValid(GCache.MatShockwave);
	RootIfValid(GCache.MatEmissiveRed);
	RootIfValid(GCache.MatEmissiveAmber);
	RootIfValid(GCache.SfxKeyClick);
	RootIfValid(GCache.SfxRadarLock);
	RootIfValid(GCache.SfxLockFail);
	RootIfValid(GCache.SfxMissileLaunch);
	RootIfValid(GCache.SfxExplosion);
	RootIfValid(GCache.SfxMissileAlert);
	RootIfValid(GCache.SfxFlareSalvo);
	RootIfValid(GCache.SfxUpgrade);
}
