#pragma once

#include "CoreMinimal.h"
#include "TypeceptorTypes.generated.h"

UENUM(BlueprintType)
enum class ETypeceptorGamePhase : uint8
{
	Combat      UMETA(DisplayName = "Combat Wave"),
	Upgrading   UMETA(DisplayName = "Roguelite Avionics Upgrade"),
	GameOver    UMETA(DisplayName = "Flight Debriefing")
};

UENUM(BlueprintType)
enum class ETypeceptorEnemyKind : uint8
{
	SwarmDrone       UMETA(DisplayName = "Swarm Drone (3-4 Letters)"),
	LightInterceptor UMETA(DisplayName = "Light Interceptor (5-7 Letters)"),
	IncomingMissile  UMETA(DisplayName = "Incoming Missile (2-3 Letters)"),
	HeavyGunship     UMETA(DisplayName = "Heavy Shielded Gunship"),
	EWJammer         UMETA(DisplayName = "EW Jammer Aircraft"),
	ArsenalBoss      UMETA(DisplayName = "Arsenal Sky Carrier Boss"),
	BossSubPart      UMETA(DisplayName = "Boss Destructible Hardpoint")
};

UENUM(BlueprintType)
enum class ETypeceptorLockState : uint8
{
	Scanning UMETA(DisplayName = "Scanning"),
	Matching UMETA(DisplayName = "Prefix Matching"),
	Locked   UMETA(DisplayName = "Fox-2 Target Locked"),
	Inbound  UMETA(DisplayName = "Missile Inbound")
};

UENUM(BlueprintType)
enum class ETypeceptorSkillId : uint8
{
	Flare  UMETA(DisplayName = "FLARE Countermeasures"),
	Focus  UMETA(DisplayName = "FOCUS Chrono Overdrive"),
	Repair UMETA(DisplayName = "REPAIR Nano Shield"),
	Salvo  UMETA(DisplayName = "SALVO Micro-Missile Barrage")
};

UENUM(BlueprintType)
enum class ETypeceptorUpgradeId : uint8
{
	TwinPylonLink = 0,
	HiveMicroPod,
	SalvoExpansion,
	HEFragWarhead,
	InitialResonance,
	SupersonicBooster,
	LaserCIWS,
	ReactiveAegis,
	FlareSiphon,
	AfterburnerOverclock,
	FCSPreReader,
	FaultStabilizer
};

USTRUCT(BlueprintType)
struct FTypeceptorUpgradeDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ETypeceptorUpgradeId Id = ETypeceptorUpgradeId::TwinPylonLink;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Archetype;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString IconAssetPath;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FLinearColor ThemeColor = FLinearColor(0.1f, 0.85f, 1.0f, 1.0f);
};

USTRUCT(BlueprintType)
struct FTypeceptorKeyStat
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 TotalHits = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	int32 TotalErrors = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	float TotalReactionSeconds = 0.0f;
};
