#include "FactoryPlayerController.h"

AFactoryPlayerController::AFactoryPlayerController()
{
    bShowMouseCursor = false;
}

void AFactoryPlayerController::BeginPlay()
{
    Super::BeginPlay();

    FInputModeGameOnly InputMode;
    InputMode.SetConsumeCaptureMouseDown(false);
    SetInputMode(InputMode);
}
