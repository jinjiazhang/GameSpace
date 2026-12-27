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
	SwarmDrone       UMETA(DisplayName = "Swarm Drone"),
	LightInterceptor UMETA(DisplayName = "Light Interceptor"),
	IncomingMissile  UMETA(DisplayName = "Incoming Missile"),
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
	Flare  UMETA(DisplayName = "flare Countermeasures"),
	Focus  UMETA(DisplayName = "focus Chrono Overdrive"),
	Repair UMETA(DisplayName = "repair Nano Shield"),
	Salvo  UMETA(DisplayName = "salvo Micro-Missile Barrage")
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

/** Single vocabulary entry loaded from editable Content/WordLists/WordList_Grade3.csv */
USTRUCT(BlueprintType)
struct FTypeceptorWordEntry
{
	GENERATED_BODY()

	/** Natural display casing (e.g. "apple", "cat", "banana"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Word;

	/** Optional Chinese translation for vocabulary memorization (e.g. "苹果"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ChineseMeaning;

	/** Curriculum difficulty tier: 1 = easy 3-4 letters, 2 = Grade-3 core, 3 = Grade-3 longer words. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 DifficultyTier = 1;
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
