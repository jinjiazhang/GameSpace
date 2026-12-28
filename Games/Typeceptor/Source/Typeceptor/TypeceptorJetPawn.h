#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TypeceptorJetPawn.generated.h"

class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

UCLASS()
class TYPECEPTOR_API ATypeceptorJetPawn : public APawn
{
	GENERATED_BODY()

public:
	ATypeceptorJetPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Returns world transform of next alternating underwing missile pylon socket and triggers launch recoil. */
	FTransform ConsumeNextMissileLaunchTransform();

	/** Triggers a 360-degree tactical barrel roll maneuver (used on FLARE / close missile intercept). */
	void TriggerBarrelRoll(float DirectionSign = 1.0f);

	/** Triggers hull hit shake and brief shield flash. */
	void TriggerDamageImpact();

	/** Triggers shield heal/absorb pulse. */
	void TriggerShieldFlash(const FLinearColor& FlashColor);

	/** Updates thruster flame scale & chase camera FOV based on current Combo and WPM. */
	void UpdateFlightIntensity(int32 CurrentCombo, float CurrentWPM, bool bFocusActive);

	/** Feeds locked/matched enemy relative offset so the fighter actively banks, pitches & hunts targets! */
	void SetCombatFocusOffset(const FVector& RelTargetOffset, bool bHasMatch, bool bExactLock);

	/** Triggers transonic Mach vapor cone burst around the fuselage. */
	void TriggerSupersonicBurst(float ScaleBoost = 1.0f);

	/** Adds camera & airframe shockwave shake when nearby missiles detonate. */
	void AddExplosionCameraShake(float Intensity);

	/** Returns current visual roll angle (deg) for immersive HUD horizon banking. */
	float GetCurrentVisualRollDeg() const;

	/** First-person cockpit HUD view vs third-person chase camera view (defaults to first-person). */
	bool IsFirstPersonView() const { return bFirstPersonView; }
	void SetFirstPersonView(bool bEnableFirstPerson);
	void ToggleCameraView();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	TObjectPtr<USceneComponent> FlightRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	TObjectPtr<UStaticMeshComponent> JetMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	TObjectPtr<UStaticMeshComponent> AfterburnerLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	TObjectPtr<UStaticMeshComponent> AfterburnerRight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	TObjectPtr<UStaticMeshComponent> ShieldSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	TObjectPtr<UPointLightComponent> ThrusterGlowLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> ChaseSpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	/** Forward cruise speed along +X through volumetric clouds (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flight")
	float CruiseSpeed = 5200.0f;

private:
	int32 NextPylonIndex = 0;
	float FlightTime = 0.0f;
	float BarrelRollAlpha = -1.0f;
	float BarrelRollDir = 1.0f;
	float RecoilKick = 0.0f;
	float DamageShake = 0.0f;
	float ShieldFlashAlpha = 0.0f;
	float TargetIntensity = 0.0f;
	float SmoothedIntensity = 0.0f;
	bool bFirstPersonView = true;
};
