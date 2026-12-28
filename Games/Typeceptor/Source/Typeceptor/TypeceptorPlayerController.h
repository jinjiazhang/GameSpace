#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TypeceptorPlayerController.generated.h"

UCLASS()
class TYPECEPTOR_API ATypeceptorPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATypeceptorPlayerController();

	using Super::InputTouch;
	virtual bool InputTouch(
		const FTouchId TouchId,
		const ETouchType::Type Type,
		const FVector2D& TouchLocation,
		const float Force,
		const uint64 Timestamp) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void HandleLetterKey(FKey PressedKey);
	void HandleSpaceKey();
	void HandleBackspaceKey();
	void HandleClearKey();
	void HandleToggleCameraKey();
	void HandleToggleVirtualKeyboardKey();
	void HandleLeftMouseClick();

	double LastTouchPressTime = -10.0;
};
