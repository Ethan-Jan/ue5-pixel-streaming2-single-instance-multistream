#include "FactoryCameraPawn.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

AFactoryCameraPawn::AFactoryCameraPawn()
{
    PrimaryActorTick.bCanEverTick = true;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Root);
    Camera->bUsePawnControlRotation = false;
}

void AFactoryCameraPawn::BeginPlay()
{
    Super::BeginPlay();

    SetActorLocation(FVector(-1800.f, -3000.f, 1200.f));
    const FRotator LookAt = (FVector::ZeroVector - GetActorLocation()).Rotation();
    Yaw = LookAt.Yaw;
    Pitch = LookAt.Pitch;
    SetActorRotation(FRotator(0.f, Yaw, 0.f));
    Camera->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
}

void AFactoryCameraPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }

    float DeltaX = 0.f;
    float DeltaY = 0.f;
    PC->GetInputMouseDelta(DeltaX, DeltaY);
    const float MouseSensitivity = 0.15f;
    Yaw += DeltaX * MouseSensitivity;
    Pitch = FMath::Clamp(Pitch - DeltaY * MouseSensitivity, -80.f, 80.f);
    SetActorRotation(FRotator(0.f, Yaw, 0.f));
    Camera->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));

    FVector Move = FVector::ZeroVector;
    if (PC->IsInputKeyDown(EKeys::W)) { Move.X += 1.f; }
    if (PC->IsInputKeyDown(EKeys::S)) { Move.X -= 1.f; }
    if (PC->IsInputKeyDown(EKeys::D)) { Move.Y += 1.f; }
    if (PC->IsInputKeyDown(EKeys::A)) { Move.Y -= 1.f; }
    if (PC->IsInputKeyDown(EKeys::E)) { Move.Z += 1.f; }
    if (PC->IsInputKeyDown(EKeys::Q)) { Move.Z -= 1.f; }

    if (!Move.IsNearlyZero())
    {
        const bool bFast = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
        const float Speed = 800.f * (bFast ? 3.f : 1.f);
        const FVector WorldMove = FRotator(0.f, Yaw, 0.f).RotateVector(Move.GetSafeNormal());
        AddActorWorldOffset(WorldMove * Speed * DeltaSeconds, true);
    }
}
