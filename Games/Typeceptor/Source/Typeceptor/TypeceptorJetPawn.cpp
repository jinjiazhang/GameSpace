#include "TypeceptorJetPawn.h"
#include "TypeceptorAssets.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr int32 kNumSpeedStreaks = 14;

	struct FSpeedStreakSlot
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		float RelX = 0.0f;
		float RelY = 0.0f;
		float RelZ = 0.0f;
		float SpeedMul = 1.0f;
	};

	/**
	 * Per-pawn high-G maneuvering & 3D supersonic VFX state.
	 * Stored externally so UCLASS memory layout remains 100% unchanged across Live Coding patches!
	 */
	struct FJetDynamicFlightState
	{
		FVector TargetFocusOffset = FVector(4800.0f, 0.0f, 360.0f);
		bool bHasMatch = false;
		bool bExactLock = false;

		float CurrentOffsetY = 0.0f;
		float CurrentOffsetZ = 0.0f;
		float SmoothedVelY = 0.0f;
		float SmoothedVelZ = 0.0f;
		float VisualRollDeg = 0.0f;
		float PylonRollKick = 0.0f;
		float BlastCameraShake = 0.0f;
		float MachConeAlpha = 0.0f;
		float MachConeScale = 1.0f;
		float PylonFlashAlpha = 0.0f;

		TWeakObjectPtr<UStaticMeshComponent> SonicBoomCone;
		TWeakObjectPtr<UStaticMeshComponent> WingtipTrailLeft;
		TWeakObjectPtr<UStaticMeshComponent> WingtipTrailRight;
		TWeakObjectPtr<UPointLightComponent> PylonFlashLight;
		FSpeedStreakSlot SpeedStreaks[kNumSpeedStreaks];
	};

	TMap<TWeakObjectPtr<const ATypeceptorJetPawn>, FJetDynamicFlightState> GJetStates;

	FJetDynamicFlightState& GetJetState(const ATypeceptorJetPawn* Jet)
	{
		return GJetStates.FindOrAdd(Jet);
	}

	void RespawnStreakCoords(FSpeedStreakSlot& Slot, int32 Index, bool bInitialRandomX)
	{
		const float Angle = (static_cast<float>(Index) / static_cast<float>(kNumSpeedStreaks)) * PI * 2.0f + FMath::FRandRange(-0.22f, 0.22f);
		// Keep center word-reading cone clear; place supersonic vapor streaks around cockpit/camera periphery!
		const float Radius = FMath::FRandRange(620.0f, 1820.0f);
		Slot.RelY = FMath::Cos(Angle) * Radius * 1.28f;
		Slot.RelZ = FMath::Sin(Angle) * Radius * 0.78f + 160.0f;
		Slot.RelX = bInitialRandomX ? FMath::FRandRange(-1500.0f, 3600.0f) : FMath::FRandRange(2800.0f, 4200.0f);
		Slot.SpeedMul = FMath::FRandRange(0.85f, 1.35f);
	}
}

ATypeceptorJetPawn::ATypeceptorJetPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	FlightRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FlightRoot"));
	SetRootComponent(FlightRoot);

	JetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("JetMesh"));
	JetMesh->SetupAttachment(FlightRoot);
	JetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	JetMesh->PrimaryComponentTick.bCanEverTick = false;

	AfterburnerLeft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AfterburnerLeft"));
	AfterburnerLeft->SetupAttachment(JetMesh, TEXT("SOCKET_Afterburner_L"));
	AfterburnerLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AfterburnerLeft->SetCastShadow(false);
	AfterburnerLeft->bDisallowNanite = true;
	AfterburnerLeft->PrimaryComponentTick.bCanEverTick = false;

	AfterburnerRight = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AfterburnerRight"));
	AfterburnerRight->SetupAttachment(JetMesh, TEXT("SOCKET_Afterburner_R"));
	AfterburnerRight->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AfterburnerRight->SetCastShadow(false);
	AfterburnerRight->bDisallowNanite = true;
	AfterburnerRight->PrimaryComponentTick.bCanEverTick = false;

	ShieldSphere = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldSphere"));
	ShieldSphere->SetupAttachment(JetMesh);
	ShieldSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldSphere->SetCastShadow(false);
	ShieldSphere->bDisallowNanite = true;
	ShieldSphere->SetRelativeScale3D(FVector(10.5f, 7.8f, 3.2f));
	ShieldSphere->SetVisibility(false);
	ShieldSphere->PrimaryComponentTick.bCanEverTick = false;

	ThrusterGlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ThrusterGlowLight"));
	ThrusterGlowLight->SetupAttachment(JetMesh);
	ThrusterGlowLight->SetRelativeLocation(FVector(-980.0f, 0.0f, 15.0f));
	ThrusterGlowLight->SetLightColor(FLinearColor(0.55f, 0.72f, 1.0f));
	ThrusterGlowLight->SetIntensity(18000.0f);
	ThrusterGlowLight->SetAttenuationRadius(2000.0f);
	ThrusterGlowLight->SetCastShadows(false);

	ChaseSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseSpringArm"));
	ChaseSpringArm->SetupAttachment(FlightRoot);
	ChaseSpringArm->TargetArmLength = 2150.0f;
	ChaseSpringArm->SocketOffset = FVector(0.0f, 0.0f, 450.0f);
	ChaseSpringArm->SetRelativeRotation(FRotator(-5.5f, 0.0f, 0.0f));
	ChaseSpringArm->bDoCollisionTest = false;
	ChaseSpringArm->bEnableCameraLag = true;
	ChaseSpringArm->CameraLagSpeed = 10.5f;
	// Cap the distance lost to camera lag as frame time and airspeed vary.
	ChaseSpringArm->CameraLagMaxDistance = 1050.0f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseSpringArm, USpringArmComponent::SocketName);
	ChaseCamera->FieldOfView = 70.0f;
	FPostProcessSettings& Grade = ChaseCamera->PostProcessSettings;
	Grade.bOverride_MotionBlurAmount = true;
	Grade.MotionBlurAmount = 0.14f;
	Grade.bOverride_BloomIntensity = true;
	Grade.BloomIntensity = 0.47f;
	Grade.bOverride_VignetteIntensity = true;
	Grade.VignetteIntensity = 0.32f;
	Grade.bOverride_ColorContrast = true;
	Grade.ColorContrast = FVector4(1.04f, 1.045f, 1.05f, 1.0f);

	CruiseSpeed = 19500.0f;
}

void ATypeceptorJetPawn::BeginPlay()
{
	Super::BeginPlay();

	// Clean up any stale map entries from previous PIE runs
	for (auto It = GJetStates.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	CruiseSpeed = 19500.0f;
	const FTypeceptorAssetCache& Assets = FTypeceptorAssetCache::Get();

	if (Assets.PlayerJetMesh)
	{
		JetMesh->SetStaticMesh(Assets.PlayerJetMesh);
	}

	if (Assets.AfterburnerConeMesh)
	{
		AfterburnerLeft->SetStaticMesh(Assets.AfterburnerConeMesh);
		AfterburnerRight->SetStaticMesh(Assets.AfterburnerConeMesh);
		if (!JetMesh->DoesSocketExist(TEXT("SOCKET_Afterburner_L")))
		{
			AfterburnerLeft->SetRelativeLocation(FVector(-955.0f, -72.0f, 12.0f));
			AfterburnerRight->SetRelativeLocation(FVector(-955.0f, 72.0f, 12.0f));
		}
		if (Assets.MatAfterburnerCyan)
		{
			for (int32 m = 0; m < FMath::Max(1, AfterburnerLeft->GetNumMaterials()); ++m)
			{
				AfterburnerLeft->SetMaterial(m, Assets.MatAfterburnerCyan);
				AfterburnerRight->SetMaterial(m, Assets.MatAfterburnerCyan);
			}
		}
	}

	if (Assets.ShieldSphereMesh)
	{
		ShieldSphere->SetStaticMesh(Assets.ShieldSphereMesh);
		if (Assets.MatShieldCyan)
		{
			for (int32 m = 0; m < FMath::Max(1, ShieldSphere->GetNumMaterials()); ++m)
			{
				ShieldSphere->SetMaterial(m, Assets.MatShieldCyan);
			}
		}
	}

	// Build dynamic 3D immersive flight VFX components (Sonic Boom Cone, Wingtip Vortex Trails, Pylon Flash & 14 Supersonic Cloud Streaks!)
	FJetDynamicFlightState& State = GetJetState(this);
	State = FJetDynamicFlightState();

	if (Assets.SonicBoomConeMesh)
	{
		UStaticMeshComponent* BoomCone = NewObject<UStaticMeshComponent>(this, TEXT("DynSonicBoomCone"));
		BoomCone->PrimaryComponentTick.bCanEverTick = false;
		BoomCone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BoomCone->SetCastShadow(false);
		BoomCone->bDisallowNanite = true;
		BoomCone->SetStaticMesh(Assets.SonicBoomConeMesh);
		if (Assets.MatShockwave)
		{
			for (int32 m = 0; m < FMath::Max(1, BoomCone->GetNumMaterials()); ++m)
			{
				BoomCone->SetMaterial(m, Assets.MatShockwave);
			}
		}
		BoomCone->SetupAttachment(JetMesh);
		BoomCone->SetRelativeLocation(FVector(-150.0f, 0.0f, 12.0f));
		BoomCone->SetVisibility(false);
		BoomCone->RegisterComponent();
		State.SonicBoomCone = BoomCone;
	}

	if (Assets.AfterburnerConeMesh)
	{
		auto CreateWingtipTrail = [&](const TCHAR* Name, const FName& SocketName, const FVector& FallbackLoc) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* Trail = NewObject<UStaticMeshComponent>(this, Name);
			Trail->PrimaryComponentTick.bCanEverTick = false;
			Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Trail->SetCastShadow(false);
			Trail->bDisallowNanite = true;
			Trail->SetStaticMesh(Assets.AfterburnerConeMesh);
			if (Assets.MatShockwave)
			{
				for (int32 m = 0; m < FMath::Max(1, Trail->GetNumMaterials()); ++m)
				{
					Trail->SetMaterial(m, Assets.MatShockwave);
				}
			}
			if (JetMesh->DoesSocketExist(SocketName))
			{
				Trail->SetupAttachment(JetMesh, SocketName);
			}
			else
			{
				Trail->SetupAttachment(JetMesh);
				Trail->SetRelativeLocation(FallbackLoc);
			}
			Trail->SetRelativeScale3D(FVector(3.2f, 0.07f, 0.07f));
			Trail->SetVisibility(false);
			Trail->RegisterComponent();
			return Trail;
		};

		State.WingtipTrailLeft = CreateWingtipTrail(TEXT("DynWingtipTrailL"), TEXT("SOCKET_Wingtip_L"), FVector(-540.0f, -642.0f, -4.0f));
		State.WingtipTrailRight = CreateWingtipTrail(TEXT("DynWingtipTrailR"), TEXT("SOCKET_Wingtip_R"), FVector(-540.0f, 642.0f, -4.0f));

		// 14 Supersonic Cloud-Rush Air Streaks tearing past the camera!
		for (int32 i = 0; i < kNumSpeedStreaks; ++i)
		{
			UStaticMeshComponent* Streak = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("DynSpeedStreak_%d"), i));
			Streak->PrimaryComponentTick.bCanEverTick = false;
			Streak->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Streak->SetCastShadow(false);
			Streak->bDisallowNanite = true;
			Streak->SetStaticMesh(Assets.AfterburnerConeMesh);
			if (Assets.MatShockwave)
			{
				for (int32 m = 0; m < FMath::Max(1, Streak->GetNumMaterials()); ++m)
				{
					Streak->SetMaterial(m, Assets.MatShockwave);
				}
			}
			Streak->SetupAttachment(FlightRoot);
			RespawnStreakCoords(State.SpeedStreaks[i], i, true);
			Streak->SetRelativeLocation(FVector(State.SpeedStreaks[i].RelX, State.SpeedStreaks[i].RelY, State.SpeedStreaks[i].RelZ));
			Streak->SetRelativeScale3D(FVector(2.3f, 0.038f, 0.038f));
			Streak->RegisterComponent();
			State.SpeedStreaks[i].Mesh = Streak;
		}
	}

	UPointLightComponent* FlashLight = NewObject<UPointLightComponent>(this, TEXT("DynPylonFlashLight"));
	FlashLight->PrimaryComponentTick.bCanEverTick = false;
	FlashLight->SetCastShadows(false);
	FlashLight->SetLightColor(FLinearColor(0.35f, 0.95f, 1.0f));
	FlashLight->SetAttenuationRadius(1600.0f);
	FlashLight->SetIntensity(0.0f);
	FlashLight->SetupAttachment(JetMesh);
	FlashLight->RegisterComponent();
	State.PylonFlashLight = FlashLight;
}

void ATypeceptorJetPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float ClampedDt = FMath::Clamp(DeltaTime, 0.001f, 0.05f);
	FlightTime += ClampedDt;
	SmoothedIntensity = FMath::FInterpTo(SmoothedIntensity, TargetIntensity, ClampedDt, 4.2f);

	FJetDynamicFlightState& State = GetJetState(this);

	// Supersonic forward flight through volumetric clouds (+X)
	const float EffectiveSpeed = CruiseSpeed * (1.0f + SmoothedIntensity * 0.58f + RecoilKick * 0.14f);
	AddActorWorldOffset(FVector(EffectiveSpeed * ClampedDt, 0.0f, 0.0f));

	// Thrilling Ace-Combat High-G Dogfight Maneuvering!
	// Combines agile combat S-turns with active target-hunting strafe & bank toward locked/matched enemies!
	const float IdleWeaveY = FMath::Sin(FlightTime * 1.38f) * 310.0f + FMath::Sin(FlightTime * 2.65f) * 95.0f;
	const float IdleWeaveZ = FMath::Cos(FlightTime * 1.72f) * 120.0f + FMath::Sin(FlightTime * 0.92f) * 45.0f;

	float DesiredY = IdleWeaveY;
	float DesiredZ = IdleWeaveZ;
	float StrafeInterp = 3.6f;

	if (State.bHasMatch)
	{
		const float HuntY = FMath::Clamp(State.TargetFocusOffset.Y * 0.36f, -580.0f, 580.0f);
		const float HuntZ = FMath::Clamp((State.TargetFocusOffset.Z - 360.0f) * 0.28f, -180.0f, 230.0f);
		DesiredY = HuntY + IdleWeaveY * (State.bExactLock ? 0.18f : 0.35f);
		DesiredZ = HuntZ + IdleWeaveZ * 0.28f;
		StrafeInterp = State.bExactLock ? 6.4f : 4.8f;
	}

	const float PrevY = State.CurrentOffsetY;
	const float PrevZ = State.CurrentOffsetZ;
	State.CurrentOffsetY = FMath::FInterpTo(State.CurrentOffsetY, DesiredY, ClampedDt, StrafeInterp);
	State.CurrentOffsetZ = FMath::FInterpTo(State.CurrentOffsetZ, DesiredZ, ClampedDt, StrafeInterp);

	const float RawVelY = (State.CurrentOffsetY - PrevY) / ClampedDt;
	const float RawVelZ = (State.CurrentOffsetZ - PrevZ) / ClampedDt;
	State.SmoothedVelY = FMath::FInterpTo(State.SmoothedVelY, RawVelY, ClampedDt, 8.5f);
	State.SmoothedVelZ = FMath::FInterpTo(State.SmoothedVelZ, RawVelZ, ClampedDt, 8.5f);

	// Realistic high-G banking roll driven by lateral turn velocity + pylon launch snap!
	float RollDeg = FMath::Clamp(State.SmoothedVelY * 0.068f, -52.0f, 52.0f) + State.PylonRollKick;
	float PitchDeg = FMath::Clamp(State.SmoothedVelZ * 0.032f, -16.0f, 18.0f) + RecoilKick * 4.2f;
	float YawDeg = FMath::Clamp(State.SmoothedVelY * 0.015f, -11.5f, 11.5f);

	// Razor-sharp 360-degree tactical aileron snap-roll!
	bool bInBarrelRoll = false;
	if (BarrelRollAlpha >= 0.0f)
	{
		bInBarrelRoll = true;
		BarrelRollAlpha += ClampedDt * 2.35f;
		if (BarrelRollAlpha >= 1.0f)
		{
			BarrelRollAlpha = -1.0f;
			bInBarrelRoll = false;
		}
		else
		{
			const float SmoothT = FMath::InterpEaseInOut(0.0f, 1.0f, BarrelRollAlpha, 2.2f);
			RollDeg += SmoothT * 360.0f * BarrelRollDir;
		}
	}

	State.VisualRollDeg = RollDeg;
	State.PylonRollKick = FMath::FInterpTo(State.PylonRollKick, 0.0f, ClampedDt, 11.0f);
	RecoilKick = FMath::FInterpTo(RecoilKick, 0.0f, ClampedDt, 12.0f);
	DamageShake = FMath::FInterpTo(DamageShake, 0.0f, ClampedDt, 9.0f);
	State.BlastCameraShake = FMath::FInterpTo(State.BlastCameraShake, 0.0f, ClampedDt, 7.5f);

	const float TotalAirframeShake = DamageShake * 42.0f + State.BlastCameraShake * 16.0f;
	const FVector ShakeOffset = (TotalAirframeShake > 0.4f)
		? FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * TotalAirframeShake
		: FVector::ZeroVector;

	JetMesh->SetRelativeLocation(FVector(-RecoilKick * 56.0f, State.CurrentOffsetY, State.CurrentOffsetZ) + ShakeOffset);
	JetMesh->SetRelativeRotation(FRotator(PitchDeg, YawDeg, RollDeg));

	// Realistic Daytime WS-10C / WS-15 Twin Inner-Throat Mach-Diamond Afterburner Plume Scaling
	const float Flicker = 0.95f + 0.10f * FMath::Sin(FlightTime * 68.0f);
	const float HighGThrust = FMath::Clamp(FMath::Abs(RollDeg) / 48.0f, 0.0f, 1.0f);
	const float PlumeLength = (0.62f + SmoothedIntensity * 0.58f + HighGThrust * 0.22f + RecoilKick * 0.30f) * Flicker;
	const float PlumeRadius = (0.76f + SmoothedIntensity * 0.14f + RecoilKick * 0.10f) * Flicker;
	AfterburnerLeft->SetRelativeScale3D(FVector(PlumeLength, PlumeRadius, PlumeRadius));
	AfterburnerRight->SetRelativeScale3D(FVector(PlumeLength, PlumeRadius, PlumeRadius));
	ThrusterGlowLight->SetIntensity((3800.0f + SmoothedIntensity * 6500.0f + RecoilKick * 4500.0f) * Flicker);

	// Authentic Airshow Wingtip Condensation Vapor Streamers (like CCAS 2022 J-20 high-G banking photo!)
	const float VortexAlpha = FMath::Max(bInBarrelRoll ? 0.90f : 0.0f,
		FMath::GetMappedRangeValueClamped(FVector2D(10.0f, 40.0f), FVector2D(0.0f, 0.90f), FMath::Abs(RollDeg)));
	const bool bShowVortex = (VortexAlpha > 0.05f);
	if (State.WingtipTrailLeft.IsValid() && State.WingtipTrailRight.IsValid())
	{
		State.WingtipTrailLeft->SetVisibility(bShowVortex);
		State.WingtipTrailRight->SetVisibility(bShowVortex);
		if (bShowVortex)
		{
			const FVector VortexScale(2.6f + VortexAlpha * 3.0f, 0.022f + VortexAlpha * 0.028f, 0.022f + VortexAlpha * 0.028f);
			State.WingtipTrailLeft->SetRelativeScale3D(VortexScale);
			State.WingtipTrailRight->SetRelativeScale3D(VortexScale);
		}
	}

	// Transonic Sonic Boom Vapor Cone eruption around fuselage waist!
	if (State.MachConeAlpha > 0.0f)
	{
		State.MachConeAlpha = FMath::Max(0.0f, State.MachConeAlpha - ClampedDt * 2.8f);
		if (State.SonicBoomCone.IsValid())
		{
			const float Progress = 1.0f - State.MachConeAlpha;
			const float ConeRad = FMath::Lerp(0.55f, 2.35f, FMath::Sqrt(Progress)) * State.MachConeScale;
			State.SonicBoomCone->SetRelativeScale3D(FVector(ConeRad * 0.72f, ConeRad, ConeRad));
			State.SonicBoomCone->SetRelativeLocation(FVector(-120.0f - Progress * 260.0f, 0.0f, 12.0f));
			State.SonicBoomCone->SetVisibility(State.MachConeAlpha > 0.02f);
		}
	}

	// Pylon missile launch flash decay
	if (State.PylonFlashAlpha > 0.0f)
	{
		State.PylonFlashAlpha = FMath::Max(0.0f, State.PylonFlashAlpha - ClampedDt * 7.5f);
		if (State.PylonFlashLight.IsValid())
		{
			State.PylonFlashLight->SetIntensity(75000.0f * State.PylonFlashAlpha);
		}
	}

	// Update 14 Subtle High-Altitude Cloud-Wisps Air Streaks streaming past camera!
	const float StreakSpeed = (29500.0f + SmoothedIntensity * 19500.0f + RecoilKick * 8500.0f);
	const float StreakLenScale = 1.6f + SmoothedIntensity * 1.5f + RecoilKick * 0.6f;
	const float StreakThick = 0.016f + SmoothedIntensity * 0.012f;
	for (int32 i = 0; i < kNumSpeedStreaks; ++i)
	{
		FSpeedStreakSlot& Slot = State.SpeedStreaks[i];
		if (!Slot.Mesh.IsValid()) continue;

		Slot.RelX -= StreakSpeed * Slot.SpeedMul * ClampedDt;
		if (Slot.RelX < -1950.0f)
		{
			RespawnStreakCoords(Slot, i, false);
		}
		Slot.Mesh->SetRelativeLocation(FVector(Slot.RelX, Slot.RelY, Slot.RelZ));
		Slot.Mesh->SetRelativeScale3D(FVector(StreakLenScale * Slot.SpeedMul, StreakThick, StreakThick));
	}

	// Dynamic G-Force Chase Camera Lag, Horizon Tilt & Speed FOV Impulse
	const FVector CamBlastJitter = (State.BlastCameraShake > 0.02f || DamageShake > 0.02f)
		? FVector(0.0f, FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * (State.BlastCameraShake * 26.0f + DamageShake * 24.0f)
		: FVector::ZeroVector;
	ChaseSpringArm->SocketOffset = FVector(0.0f, State.CurrentOffsetY * 0.34f, 510.0f + State.CurrentOffsetZ * 0.22f) + CamBlastJitter;

	const float TargetCamRoll = FMath::Clamp(RollDeg * 0.13f, -7.5f, 7.5f);
	const FRotator CurCamRot = ChaseCamera->GetRelativeRotation();
	ChaseCamera->SetRelativeRotation(FRotator(0.0f, 0.0f, FMath::FInterpTo(CurCamRot.Roll, TargetCamRoll, ClampedDt, 6.0f)));

	bool bPortraitViewport = false;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D ViewportSize(1920.0f, 1080.0f);
		GEngine->GameViewport->GetViewportSize(ViewportSize);
		bPortraitViewport = (ViewportSize.Y > ViewportSize.X && ViewportSize.X > 1.0f);
	}

	const float PortraitFovBoost = bPortraitViewport ? 12.0f : 0.0f;
	const float TargetFOV = 69.0f + PortraitFovBoost + SmoothedIntensity * 9.5f + HighGThrust * 2.5f + RecoilKick * 3.5f;
	ChaseCamera->SetFieldOfView(FMath::FInterpTo(ChaseCamera->FieldOfView, TargetFOV, ClampedDt, 6.5f));

	// Keep sci-fi energy shield sphere hidden on realistic J-20 airframe!
	ShieldFlashAlpha = 0.0f;
	if (ShieldSphere->IsVisible())
	{
		ShieldSphere->SetVisibility(false);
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

	FJetDynamicFlightState& State = GetJetState(this);
	const float WingSign = (Idx % 2 == 0) ? 1.0f : -1.0f;
	State.PylonRollKick = -WingSign * 14.5f;
	State.PylonFlashAlpha = 1.0f;
	if (State.PylonFlashLight.IsValid())
	{
		State.PylonFlashLight->SetRelativeLocation(FallbackOffsets[Idx]);
		State.PylonFlashLight->SetIntensity(75000.0f);
	}

	TriggerSupersonicBurst(0.95f);

	if (JetMesh && JetMesh->DoesSocketExist(PylonSockets[Idx]))
	{
		return FTransform(JetMesh->GetComponentRotation(), JetMesh->GetSocketLocation(PylonSockets[Idx]));
	}
	const FVector WorldPos = JetMesh ? JetMesh->GetComponentTransform().TransformPosition(FallbackOffsets[Idx]) : GetActorLocation();
	return FTransform(JetMesh ? JetMesh->GetComponentRotation() : GetActorRotation(), WorldPos);
}

void ATypeceptorJetPawn::TriggerBarrelRoll(float DirectionSign)
{
	if (BarrelRollAlpha < 0.0f)
	{
		BarrelRollAlpha = 0.0f;
		BarrelRollDir = (DirectionSign >= 0.0f) ? 1.0f : -1.0f;
		TriggerSupersonicBurst(1.25f);
	}
}

void ATypeceptorJetPawn::TriggerDamageImpact()
{
	DamageShake = 1.0f;
}

void ATypeceptorJetPawn::TriggerShieldFlash(const FLinearColor& FlashColor)
{
}

void ATypeceptorJetPawn::UpdateFlightIntensity(int32 CurrentCombo, float CurrentWPM, bool bFocusActive)
{
	const float ComboNorm = FMath::Clamp(CurrentCombo / 18.0f, 0.0f, 1.0f);
	const float WpmNorm = FMath::Clamp(CurrentWPM / 65.0f, 0.0f, 1.0f);
	TargetIntensity = FMath::Clamp(ComboNorm * 0.60f + WpmNorm * 0.40f + (bFocusActive ? 0.35f : 0.0f), 0.0f, 1.35f);
}

void ATypeceptorJetPawn::SetCombatFocusOffset(const FVector& RelTargetOffset, bool bHasMatch, bool bExactLock)
{
	FJetDynamicFlightState& State = GetJetState(this);
	State.TargetFocusOffset = RelTargetOffset;
	State.bHasMatch = bHasMatch;
	State.bExactLock = bExactLock;
}

void ATypeceptorJetPawn::TriggerSupersonicBurst(float ScaleBoost)
{
	FJetDynamicFlightState& State = GetJetState(this);
	State.MachConeAlpha = 1.0f;
	State.MachConeScale = ScaleBoost;
	if (State.SonicBoomCone.IsValid())
	{
		State.SonicBoomCone->SetVisibility(true);
	}
}

void ATypeceptorJetPawn::AddExplosionCameraShake(float Intensity)
{
	FJetDynamicFlightState& State = GetJetState(this);
	State.BlastCameraShake = FMath::Clamp(State.BlastCameraShake + Intensity, 0.0f, 1.6f);
}

float ATypeceptorJetPawn::GetCurrentVisualRollDeg() const
{
	if (const FJetDynamicFlightState* Found = GJetStates.Find(this))
	{
		return Found->VisualRollDeg;
	}
	return 0.0f;
}
