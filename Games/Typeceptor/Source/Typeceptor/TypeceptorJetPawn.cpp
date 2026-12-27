#include "TypeceptorJetPawn.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

ATypeceptorJetPawn::ATypeceptorJetPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	FlightRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FlightRoot"));
	SetRootComponent(FlightRoot);

	JetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JetMesh"));
	JetMesh->SetupAttachment(FlightRoot);
	JetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	AfterburnerLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AfterburnerLeft"));
	AfterburnerLeft->SetupAttachment(JetMesh, TEXT("SOCKET_Afterburner_L"));
	AfterburnerLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AfterburnerLeft->SetCastShadow(false);

	AfterburnerRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AfterburnerRight"));
	AfterburnerRight->SetupAttachment(JetMesh, TEXT("SOCKET_Afterburner_R"));
	AfterburnerRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AfterburnerRight->SetCastShadow(false);

	ShieldSphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldSphere"));
	ShieldSphere->SetupAttachment(JetMesh);
	ShieldSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldSphere->SetCastShadow(false);
	ShieldSphere->SetRelativeScale3D(FVector(10.5f, 7.8f, 3.2f));
	ShieldSphere->SetVisibility(false);

	ThrusterGlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ThrusterGlowLight"));
	ThrusterGlowLight->SetupAttachment(JetMesh);
	ThrusterGlowLight->SetRelativeLocation(FVector(-860.0f, 0.0f, 15.0f));
	ThrusterGlowLight->SetLightColor(FLinearColor(0.05f, 0.85f, 1.0f));
	ThrusterGlowLight->SetIntensity(18000.0f);
	ThrusterGlowLight->SetAttenuationRadius(1800.0f);
	ThrusterGlowLight->SetCastShadows(false);

	ChaseSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseSpringArm"));
	ChaseSpringArm->SetupAttachment(FlightRoot);
	ChaseSpringArm->TargetArmLength = 1900.0f;
	ChaseSpringArm->SocketOffset = FVector(0.0f, 0.0f, 430.0f);
	ChaseSpringArm->SetRelativeRotation(FRotator(-5.5f, 0.0f, 0.0f));
	ChaseSpringArm->bDoCollisionTest = false;
	ChaseSpringArm->bEnableCameraLag = true;
	ChaseSpringArm->CameraLagSpeed = 8.0f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseSpringArm, USpringArmComponent::SocketName);
	ChaseCamera->FieldOfView = 66.0f;
}

void ATypeceptorJetPawn::BeginPlay()
{
	Super::BeginPlay();

	if (!JetMesh->GetStaticMesh())
	{
		if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/Meshes/SM_PlayerJet_Typeceptor.SM_PlayerJet_Typeceptor")))
		{
			JetMesh->SetStaticMesh(Mesh);
		}
	}

	if (UStaticMesh* AbMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_AfterburnerCone.SM_VFX_AfterburnerCone")))
	{
		AfterburnerLeft->SetStaticMesh(AbMesh);
		AfterburnerRight->SetStaticMesh(AbMesh);
		if (!JetMesh->DoesSocketExist(TEXT("SOCKET_Afterburner_L")))
		{
			AfterburnerLeft->SetRelativeLocation(FVector(-815.0f, -68.0f, 3.0f));
			AfterburnerRight->SetRelativeLocation(FVector(-815.0f, 68.0f, 3.0f));
		}
		if (UMaterialInterface* CyanMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_AfterburnerCyan.M_VFX_AfterburnerCyan")))
		{
			AfterburnerLeft->SetMaterial(0, CyanMat);
			AfterburnerRight->SetMaterial(0, CyanMat);
		}
		else if (UMaterialInterface* FallbackCyan = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Meshes/M_Emissive_Cyan.M_Emissive_Cyan")))
		{
			AfterburnerLeft->SetMaterial(0, FallbackCyan);
			AfterburnerRight->SetMaterial(0, FallbackCyan);
		}
	}

	if (UStaticMesh* ShMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Typeceptor/VFX/Meshes/SM_VFX_ShieldHexSphere.SM_VFX_ShieldHexSphere")))
	{
		ShieldSphere->SetStaticMesh(ShMesh);
		if (UMaterialInterface* ShMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Typeceptor/Materials/M_VFX_ShieldCyan.M_VFX_ShieldCyan")))
		{
			ShieldSphere->SetMaterial(0, ShMat);
		}
	}
}

void ATypeceptorJetPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	FlightTime += DeltaTime;
	SmoothedIntensity = FMath::FInterpTo(SmoothedIntensity, TargetIntensity, DeltaTime, 3.5f);

	// Advance forward through the high-altitude volumetric cloud airspace (+X)
	const float EffectiveSpeed = CruiseSpeed * (1.0f + SmoothedIntensity * 0.45f);
	AddActorWorldOffset(FVector(EffectiveSpeed * DeltaTime, 0.0f, 0.0f));

	// Keep world X bounded over multi-hour endless runs to maintain crisp float precision? UE5 uses LWC double precision, so seamless!
	// Procedural aerodynamic banking & pitch weave
	const float WeaveY = FMath::Sin(FlightTime * 0.75f) * 140.0f;
	const float WeaveZ = FMath::Cos(FlightTime * 1.15f) * 55.0f;
	float RollDeg = FMath::Cos(FlightTime * 0.75f) * (11.0f + SmoothedIntensity * 9.0f);
	float PitchDeg = -FMath::Sin(FlightTime * 1.15f) * 3.2f + RecoilKick * 2.5f;

	// Barrel roll override
	if (BarrelRollAlpha >= 0.0f)
	{
		BarrelRollAlpha += DeltaTime * 1.85f;
		if (BarrelRollAlpha >= 1.0f)
		{
			BarrelRollAlpha = -1.0f;
		}
		else
		{
			const float SmoothT = FMath::InterpEaseInOut(0.0f, 1.0f, BarrelRollAlpha, 2.0f);
			RollDeg += SmoothT * 360.0f * BarrelRollDir;
		}
	}

	RecoilKick = FMath::FInterpTo(RecoilKick, 0.0f, DeltaTime, 12.0f);
	DamageShake = FMath::FInterpTo(DamageShake, 0.0f, DeltaTime, 9.0f);

	const FVector ShakeOffset = (DamageShake > 0.02f)
		? FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * (DamageShake * 38.0f)
		: FVector::ZeroVector;

	JetMesh->SetRelativeLocation(FVector(-RecoilKick * 42.0f, WeaveY, WeaveZ) + ShakeOffset);
	JetMesh->SetRelativeRotation(FRotator(PitchDeg, FMath::Sin(FlightTime * 0.75f) * 2.5f, RollDeg));

	// Dynamic supersonic afterburner plume flicker & length scaling
	const float Flicker = 0.92f + 0.14f * FMath::Sin(FlightTime * 54.0f);
	const float PlumeLength = (0.75f + SmoothedIntensity * 1.05f + RecoilKick * 0.35f) * Flicker;
	const float PlumeRadius = (0.85f + SmoothedIntensity * 0.25f) * Flicker;
	AfterburnerLeft->SetRelativeScale3D(FVector(PlumeLength, PlumeRadius, PlumeRadius));
	AfterburnerRight->SetRelativeScale3D(FVector(PlumeLength, PlumeRadius, PlumeRadius));
	ThrusterGlowLight->SetIntensity((16000.0f + SmoothedIntensity * 26000.0f) * Flicker);

	// Dynamic Chase Camera FOV impulse (telephoto 66 deg base keeps forward enemy aircraft large and clear!)
	ChaseCamera->SetFieldOfView(FMath::FInterpTo(ChaseCamera->FieldOfView, 66.0f + SmoothedIntensity * 7.0f + RecoilKick * 2.0f, DeltaTime, 5.0f));

	if (ShieldFlashAlpha > 0.0f)
	{
		ShieldFlashAlpha -= DeltaTime * 2.4f;
		ShieldSphere->SetVisibility(ShieldFlashAlpha > 0.0f);
	}
}

FTransform ATypeceptorJetPawn::ConsumeNextMissileLaunchTransform()
{
	static const FName PylonSockets[4] = {
		TEXT("SOCKET_Missile_Inner_R"),
		TEXT("SOCKET_Missile_Inner_L"),
		TEXT("SOCKET_Missile_Outer_R"),
		TEXT("SOCKET_Missile_Outer_L")
	};
	static const FVector FallbackOffsets[4] = {
		FVector(-210.0f,  255.0f, -34.0f),
		FVector(-210.0f, -255.0f, -34.0f),
		FVector(-295.0f,  405.0f, -37.0f),
		FVector(-295.0f, -405.0f, -37.0f)
	};

	const int32 Idx = NextPylonIndex % 4;
	NextPylonIndex = (NextPylonIndex + 1) % 4;
	RecoilKick = 1.0f;

	if (JetMesh && JetMesh->DoesSocketExist(PylonSockets[Idx]))
	{
		return FTransform(GetActorRotation(), JetMesh->GetSocketLocation(PylonSockets[Idx]));
	}
	const FVector WorldPos = JetMesh ? JetMesh->GetComponentTransform().TransformPosition(FallbackOffsets[Idx]) : GetActorLocation();
	return FTransform(GetActorRotation(), WorldPos);
}

void ATypeceptorJetPawn::TriggerBarrelRoll(float DirectionSign)
{
	if (BarrelRollAlpha < 0.0f)
	{
		BarrelRollAlpha = 0.0f;
		BarrelRollDir = (DirectionSign >= 0.0f) ? 1.0f : -1.0f;
	}
}

void ATypeceptorJetPawn::TriggerDamageImpact()
{
	DamageShake = 1.0f;
	ShieldFlashAlpha = 0.65f;
	ShieldSphere->SetVisibility(true);
}

void ATypeceptorJetPawn::TriggerShieldFlash(const FLinearColor& FlashColor)
{
	ShieldFlashAlpha = 0.85f;
	ShieldSphere->SetVisibility(true);
}

void ATypeceptorJetPawn::UpdateFlightIntensity(int32 CurrentCombo, float CurrentWPM, bool bFocusActive)
{
	const float ComboNorm = FMath::Clamp(CurrentCombo / 25.0f, 0.0f, 1.0f);
	const float WpmNorm = FMath::Clamp(CurrentWPM / 75.0f, 0.0f, 1.0f);
	TargetIntensity = FMath::Clamp(ComboNorm * 0.55f + WpmNorm * 0.45f + (bFocusActive ? 0.3f : 0.0f), 0.0f, 1.25f);
}
