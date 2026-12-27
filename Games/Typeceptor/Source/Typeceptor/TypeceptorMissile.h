#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TypeceptorMissile.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class ATypeceptorEnemy;

/**
 * 3D Mid-Air Airburst Explosion + Supersonic Shockwave + Tumbling Molten Armor Debris Shards!
 */
UCLASS()
class TYPECEPTOR_API ATypeceptorExplosionFX : public AActor
{
	GENERATED_BODY()

public:
	ATypeceptorExplosionFX();

	void InitializeExplosion(float InScaleMultiplier, const FLinearColor& InColor);
	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FireballCore;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ShockwaveCone;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> BlastFlashLight;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> DebrisShards;

	TArray<FVector> DebrisVelocities;
	TArray<FRotator> DebrisSpins;
	float Age = 0.0f;
	float MaxDuration = 1.35f;
	float ScaleMul = 1.0f;
};

/**
 * Countermeasure Decoy Flare Actor ejected during FLARE salvo!
 */
UCLASS()
class TYPECEPTOR_API ATypeceptorFlareFX : public AActor
{
	GENERATED_BODY()

public:
	ATypeceptorFlareFX();
	void InitializeFlare(const FVector& InVelocity);
	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FlareCore;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> FlareLight;

	FVector Velocity = FVector::ZeroVector;
	float Age = 0.0f;
};

/**
 * Persistent 3D Curving Smoke Ribbon Trail left across the sky by Fox-2 & Enemy Missiles!
 */
UCLASS()
class TYPECEPTOR_API ATypeceptorSmokeTrailFX : public AActor
{
	GENERATED_BODY()

public:
	ATypeceptorSmokeTrailFX();

	void InitializeTrail(bool bEnemyRedTint);
	void PushSamplePoint(const FVector& NewPoint);
	void DetachAndFade();
	virtual void Tick(float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> RibbonSegments;

	TArray<FVector> KnotPoints;
	TArray<float> KnotAges;
	bool bDetached = false;
	float DetachedTime = 0.0f;
};

/**
 * Fox-Two Air-to-Air Homing Missile with Smoke Trail & Proportional Navigation Pursuit.
 */
UCLASS()
class TYPECEPTOR_API ATypeceptorMissile : public AActor
{
	GENERATED_BODY()

public:
	ATypeceptorMissile();

	void LaunchAtTarget(ATypeceptorEnemy* InTarget, float InBaseForwardSpeed, float InSpeedMultiplier, bool bInHighExplosive);
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Missile")
	TObjectPtr<UStaticMeshComponent> MissileMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Missile")
	TObjectPtr<UStaticMeshComponent> PlumeCone;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Missile")
	TObjectPtr<UPointLightComponent> MotorLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Missile")
	TObjectPtr<UNiagaraComponent> SmokeTrailNiagara;

private:
	void DetonateAt(const FVector& DetonationLoc);

	TWeakObjectPtr<ATypeceptorEnemy> LockedTarget;
	TWeakObjectPtr<ATypeceptorSmokeTrailFX> ActiveSmokeTrail;
	FVector LastKnownTargetPos = FVector::ZeroVector;
	FVector LastTrailSamplePos = FVector::ZeroVector;
	FVector CurrentVelocity = FVector::ZeroVector;
	float FlightAge = 0.0f;
	float MissileSpeed = 16500.0f;
	float TurnRateDeg = 280.0f;
	bool bHighExplosive = false;
};
