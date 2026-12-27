#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TypeceptorTypes.h"
#include "TypeceptorEnemy.generated.h"

class UStaticMeshComponent;
class ATypeceptorGameMode;

UCLASS()
class TYPECEPTOR_API ATypeceptorEnemy : public AActor
{
	GENERATED_BODY()

public:
	ATypeceptorEnemy();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Configures this enemy right after spawning (preserves natural lowercase Word + ChineseMeaning). */
	void InitializeEnemy(
		ATypeceptorGameMode* InGameMode,
		ETypeceptorEnemyKind InKind,
		const FTypeceptorWordEntry& InWordEntry,
		const FVector& InFormationOffset,
		int32 InWaveNumber,
		ATypeceptorEnemy* InParentBoss = nullptr,
		FName InAttachSocket = NAME_None);

	/** Called when a locked Fox-2 player missile impacts this enemy! Returns true if completely destroyed. */
	bool ReceiveMissileImpact(const FVector& ImpactPoint);

	/** Trims the last letter off the word (HE Frag Warhead upgrade effect), keeping at least 2 letters. */
	void TrimLastLetter();

	/** Applies EMP stun freeze for DurationSeconds (Initial Resonance upgrade effect). */
	void ApplyEmpStun(float DurationSeconds);

	/** World anchor location for HUD reticle & word projection. */
	FVector GetHudWorldAnchor() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<USceneComponent> RootPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> EnemyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> ShieldMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> ThrusterConeLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UStaticMeshComponent> ThrusterConeRight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	ETypeceptorEnemyKind EnemyKind = ETypeceptorEnemyKind::LightInterceptor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	FString AssignedWord;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	FString ChineseMeaning;

	/** Remaining armor phases (HeavyGunship = 2, ArsenalBoss core = 3, regular = 1). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	int32 RemainingStages = 1;

	/** True once the player pressed Space to launch a guaranteed-kill missile at the current stage word. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	bool bMissileInbound = false;

	/** True if this is the ArsenalBoss hull while its modular sub-parts are still alive (core shielded!). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	bool bCoreProtectedByParts = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	int32 AliveSubPartCount = 0;

	/** Normalized 0..1 attack/impact urgency used by HUD warning pulse. */
	float GetThreatUrgency() const;

private:
	TWeakObjectPtr<ATypeceptorGameMode> OwnerGameMode;
	TWeakObjectPtr<ATypeceptorEnemy> ParentBoss;

	FVector FormationOffset = FVector(7500.0f, 0.0f, 200.0f);
	float SpawnWave = 1.0f;
	float LifeTime = 0.0f;
	float PhaseSeed = 0.0f;
	float AttackCooldown = 6.0f;
	float AttackTimer = 0.0f;
	float EmpStunRemaining = 0.0f;
	float ApproachProgress = 0.0f; // For SwarmDrone & IncomingMissile closing in on player
	float CloseDuration = 9.0f;
};
