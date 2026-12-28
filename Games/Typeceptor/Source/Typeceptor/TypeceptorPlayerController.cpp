#include "TypeceptorPlayerController.h"
#include "TypeceptorGameMode.h"
#include "TypeceptorJetPawn.h"
#include "TypeceptorHUD.h"
#include "InputCoreTypes.h"
#include "Components/InputComponent.h"
#include "Framework/Application/SlateApplication.h"

ATypeceptorPlayerController::ATypeceptorPlayerController()
{
	// Keep mouse cursor visible & free on desktop, while enabling touch events for iPad / mobile!
#if PLATFORM_IOS || PLATFORM_ANDROID
	bShowMouseCursor = false;
#else
	bShowMouseCursor = true;
#endif
	bEnableClickEvents = true;
	bEnableTouchEvents = true;
	bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

void ATypeceptorPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// Explicitly disable UE's built-in virtual thumbstick overlay so touch presses go straight to HUD & virtual keyboard!
	ActivateTouchInterface(nullptr);

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);

	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

void ATypeceptorPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!InputComponent) return;

	static const FKey AlphaKeys[26] = {
		EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G,
		EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::M, EKeys::N,
		EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U,
		EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z
	};

	for (int32 i = 0; i < 26; ++i)
	{
		FInputKeyBinding KeyBinding(FInputChord(AlphaKeys[i]), IE_Pressed);
		KeyBinding.bConsumeInput = true;
		const FKey CapturedKey = AlphaKeys[i];
		KeyBinding.KeyDelegate.GetDelegateForManualSet().BindLambda([this, CapturedKey]()
		{
			HandleLetterKey(CapturedKey);
		});
		InputComponent->KeyBindings.Add(MoveTemp(KeyBinding));
	}

	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ATypeceptorPlayerController::HandleSpaceKey);
	InputComponent->BindKey(EKeys::BackSpace, IE_Pressed, this, &ATypeceptorPlayerController::HandleBackspaceKey);
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ATypeceptorPlayerController::HandleClearKey);
	InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ATypeceptorPlayerController::HandleToggleCameraKey);
	InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ATypeceptorPlayerController::HandleToggleVirtualKeyboardKey);

	// Direct 1 / 2 / 3 shortcut keys for instant Chinese upgrade card selection!
	static const FKey ChoiceKeys[6] = {
		EKeys::One, EKeys::Two, EKeys::Three,
		EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree
	};
	for (int32 i = 0; i < 6; ++i)
	{
		const int32 CardIdx = i % 3;
		FInputKeyBinding NumBind(FInputChord(ChoiceKeys[i]), IE_Pressed);
		NumBind.bConsumeInput = true;
		NumBind.KeyDelegate.GetDelegateForManualSet().BindLambda([this, CardIdx]()
		{
			if (UWorld* World = GetWorld())
			{
				if (ATypeceptorGameMode* GM = World->GetAuthGameMode<ATypeceptorGameMode>())
				{
					GM->SelectUpgradeByIndex(CardIdx);
				}
			}
		});
		InputComponent->KeyBindings.Add(MoveTemp(NumBind));
	}

	// Left Mouse Click routes to HUD interactive buttons while keeping cursor unlocked and returning focus to game viewport!
	FInputKeyBinding ClickBinding(FInputChord(EKeys::LeftMouseButton), IE_Pressed);
	ClickBinding.bConsumeInput = false;
	ClickBinding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ATypeceptorPlayerController::HandleLeftMouseClick);
	InputComponent->KeyBindings.Add(MoveTemp(ClickBinding));
}

void ATypeceptorPlayerController::HandleLetterKey(FKey PressedKey)
{
	const FString KeyStr = PressedKey.GetFName().ToString();
	if (KeyStr.Len() == 1 && FChar::IsAlpha(KeyStr[0]))
	{
		if (UWorld* World = GetWorld())
		{
			if (ATypeceptorGameMode* GM = World->GetAuthGameMode<ATypeceptorGameMode>())
			{
				GM->OnAlphaKeyPressed(FChar::ToUpper(KeyStr[0]));
			}
		}
	}
}

void ATypeceptorPlayerController::HandleSpaceKey()
{
	if (UWorld* World = GetWorld())
	{
		if (ATypeceptorGameMode* GM = World->GetAuthGameMode<ATypeceptorGameMode>())
		{
			GM->OnSpaceLaunchPressed();
		}
	}
}

void ATypeceptorPlayerController::HandleBackspaceKey()
{
	if (UWorld* World = GetWorld())
	{
		if (ATypeceptorGameMode* GM = World->GetAuthGameMode<ATypeceptorGameMode>())
		{
			GM->OnBackspacePressed();
		}
	}
}

void ATypeceptorPlayerController::HandleClearKey()
{
	if (UWorld* World = GetWorld())
	{
		if (ATypeceptorGameMode* GM = World->GetAuthGameMode<ATypeceptorGameMode>())
		{
			GM->OnClearBufferPressed();
		}
	}
}

void ATypeceptorPlayerController::HandleToggleCameraKey()
{
	if (UWorld* World = GetWorld())
	{
		if (ATypeceptorGameMode* GM = World->GetAuthGameMode<ATypeceptorGameMode>())
		{
			if (ATypeceptorJetPawn* Jet = GM->GetPlayerJet())
			{
				Jet->ToggleCameraView();
			}
		}
	}
}

void ATypeceptorPlayerController::HandleToggleVirtualKeyboardKey()
{
	if (ATypeceptorHUD* TypeHUD = Cast<ATypeceptorHUD>(GetHUD()))
	{
		TypeHUD->ToggleVirtualKeyboard();
	}
}

void ATypeceptorPlayerController::HandleLeftMouseClick()
{
	// Avoid double-triggering if a touch press just synthesized a mouse event on mobile.
	if ((FPlatformTime::Seconds() - LastTouchPressTime) < 0.08)
	{
		return;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (GetMousePosition(MouseX, MouseY))
	{
		if (ATypeceptorHUD* TypeHUD = Cast<ATypeceptorHUD>(GetHUD()))
		{
			TypeHUD->HandleViewportTouch(FVector2D(MouseX, MouseY));
		}
	}

	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

bool ATypeceptorPlayerController::InputTouch(
	const FTouchId TouchId,
	const ETouchType::Type Type,
	const FVector2D& TouchLocation,
	const float Force,
	const uint64 Timestamp)
{
	if (Type == ETouchType::Began)
	{
		LastTouchPressTime = FPlatformTime::Seconds();
		if (ATypeceptorHUD* TypeHUD = Cast<ATypeceptorHUD>(GetHUD()))
		{
			if (TypeHUD->HandleViewportTouch(TouchLocation))
			{
				return true;
			}
		}
	}
	return Super::InputTouch(TouchId, Type, TouchLocation, Force, Timestamp);
}
