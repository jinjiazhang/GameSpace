#include "TypeceptorPlayerController.h"
#include "TypeceptorGameMode.h"
#include "InputCoreTypes.h"
#include "Components/InputComponent.h"

ATypeceptorPlayerController::ATypeceptorPlayerController()
{
	bShowMouseCursor = false;
}

void ATypeceptorPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameOnly GameInputMode;
	SetInputMode(GameInputMode);
}

void ATypeceptorPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (!InputComponent) return;

	// Bind all 26 English letters A..Z directly (case-insensitive regardless of Shift/CapsLock!)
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

	// SpaceBar -> Fox-2 Missile Launch / Confirm Command
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ATypeceptorPlayerController::HandleSpaceKey);

	// BackSpace -> Delete last typed character
	InputComponent->BindKey(EKeys::BackSpace, IE_Pressed, this, &ATypeceptorPlayerController::HandleBackspaceKey);

	// Tab -> Fast clear entire input buffer
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ATypeceptorPlayerController::HandleClearKey);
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
