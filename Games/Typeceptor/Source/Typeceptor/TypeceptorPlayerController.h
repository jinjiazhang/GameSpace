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

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void HandleLetterKey(FKey PressedKey);
	void HandleSpaceKey();
	void HandleBackspaceKey();
	void HandleClearKey();
	void HandleLeftMouseClick();
	void HandleTouchPressed(ETouchIndex::Type FingerIndex, FVector Location);

	double LastTouchPressTime = -10.0;
};
