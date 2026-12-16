#include "FactoryStreamActor.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "IPixelStreaming2Module.h"
#include "IPixelStreaming2Streamer.h"
#include "IPixelStreaming2VideoProducer.h"
#include "IPixelStreaming2InputHandler.h"
#include "PixelCaptureInputFrameRHI.h"
#include "PixelCaptureFrameMetadata.h"
#include "Serialization/MemoryReader.h"
#include "RHI.h"
#include "TextureRenderTargetResource.h"

namespace
{
    // Official Pixel Streaming frontend "to streamer" key codes (KeyboardController.ts / KeyCodes.ts).
    constexpr uint8 KeyCodeW = 87;
    constexpr uint8 KeyCodeA = 65;
    constexpr uint8 KeyCodeS = 83;
    constexpr uint8 KeyCodeD = 68;
    constexpr uint8 KeyCodeQ = 81;
    constexpr uint8 KeyCodeE = 69;
    constexpr uint8 KeyCodeShift = 16;
    constexpr uint8 KeyCodeRightShift = 253;

    void ReadNothing(FString /*SourceId*/, FMemoryReader /*Message*/) {}
}

AFactoryStreamActor::AFactoryStreamActor()
{
    PrimaryActorTick.bCanEverTick = true;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;
}

void AFactoryStreamActor::BeginPlay()
{
    Super::BeginPlay();
}

bool AFactoryStreamActor::SetupStream(const FString& InStreamId, const FString& InSignallingUrl, int32 Width, int32 Height, int32 Fps, const FVector& SpawnLocation, const FRotator& SpawnRotation)
{
    StreamId = InStreamId;
    FrameWidth = Width;
    FrameHeight = Height;
    Yaw = SpawnRotation.Yaw;
    Pitch = SpawnRotation.Pitch;
    SetActorLocationAndRotation(SpawnLocation, FRotator(Pitch, Yaw, 0.f));

    RenderTarget = NewObject<UTextureRenderTarget2D>(this);
    RenderTarget->InitAutoFormat(Width, Height);
    RenderTarget->UpdateResourceImmediate(true);

    Capture = NewObject<USceneCaptureComponent2D>(this);
    Capture->SetupAttachment(RootComponent);
    Capture->RegisterComponent();
    Capture->TextureTarget = RenderTarget;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->bCaptureEveryFrame = true;
    Capture->bCaptureOnMovement = false;
    Capture->FOVAngle = 90.f;

    IPixelStreaming2Module& Module = IPixelStreaming2Module::Get();
    Streamer = Module.CreateStreamer(StreamId, TOptional<FString>());
    if (!Streamer.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryStream %s] CreateStreamer failed"), *StreamId);
        return false;
    }

    Producer = Module.CreateVideoProducer();
    if (!Producer.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryStream %s] CreateVideoProducer failed"), *StreamId);
        return false;
    }

    Streamer->SetVideoProducer(Producer);
    Streamer->SetStreamFPS(Fps);
    Streamer->SetConnectionURL(InSignallingUrl);
    Streamer->SetSignallingServerURL(InSignallingUrl);

    InputHandler = Streamer->GetInputHandler().Pin();
    if (!InputHandler.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryStream %s] streamer has no input handler"), *StreamId);
        return false;
    }

    // Override the default handlers so input from this browser only drives this session's camera.
    InputHandler->RegisterMessageHandler(TEXT("KeyDown"), [this](FString, FMemoryReader Message)
    {
        uint8 KeyCode = 0;
        uint8 IsRepeat = 0;
        Message << KeyCode;
        Message << IsRepeat;
        HandleKeyDown(KeyCode, IsRepeat != 0);
    });
    InputHandler->RegisterMessageHandler(TEXT("KeyUp"), [this](FString, FMemoryReader Message)
    {
        uint8 KeyCode = 0;
        Message << KeyCode;
        HandleKeyUp(KeyCode);
    });
    InputHandler->RegisterMessageHandler(TEXT("MouseMove"), [this](FString, FMemoryReader Message)
    {
        uint16 X = 0;
        uint16 Y = 0;
        int16 DeltaX = 0;
        int16 DeltaY = 0;
        Message << X;
        Message << Y;
        Message << DeltaX;
        Message << DeltaY;
        HandleMouseDelta(DeltaX, DeltaY);
    });

    // Keep the remaining keyboard/mouse messages away from the local viewport.
    InputHandler->RegisterMessageHandler(TEXT("KeyPress"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseEnter"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseLeave"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseDown"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseUp"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseWheel"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseDouble"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("Command"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("TextboxEntry"), &ReadNothing);

    Streamer->StartStreaming();
    bStreamReady = true;
    UE_LOG(LogTemp, Display, TEXT("[FactoryStream %s] streaming %dx%d@%d to %s"), *StreamId, Width, Height, Fps, *InSignallingUrl);
    return true;
}

void AFactoryStreamActor::HandleKeyDown(uint8 KeyCode, bool bRepeat)
{
    if (!bRepeat)
    {
        PressedKeys.Add(KeyCode);
    }
}

void AFactoryStreamActor::HandleKeyUp(uint8 KeyCode)
{
    PressedKeys.Remove(KeyCode);
}

void AFactoryStreamActor::HandleMouseDelta(int16 DeltaX, int16 DeltaY)
{
    const float Sensitivity = 0.15f;
    Yaw += static_cast<float>(DeltaX) * Sensitivity;
    Pitch = FMath::Clamp(Pitch - static_cast<float>(DeltaY) * Sensitivity, -80.f, 80.f);
}

void AFactoryStreamActor::MoveCamera(float DeltaSeconds)
{
    FVector Move = FVector::ZeroVector;
    if (PressedKeys.Contains(KeyCodeW)) { Move.X += 1.f; }
    if (PressedKeys.Contains(KeyCodeS)) { Move.X -= 1.f; }
    if (PressedKeys.Contains(KeyCodeD)) { Move.Y += 1.f; }
    if (PressedKeys.Contains(KeyCodeA)) { Move.Y -= 1.f; }
    if (PressedKeys.Contains(KeyCodeE)) { Move.Z += 1.f; }
    if (PressedKeys.Contains(KeyCodeQ)) { Move.Z -= 1.f; }

    FVector Location = GetActorLocation();
    if (!Move.IsNearlyZero())
    {
        const bool bFast = PressedKeys.Contains(KeyCodeShift) || PressedKeys.Contains(KeyCodeRightShift);
        const float Speed = 800.f * (bFast ? 3.f : 1.f);
        const FVector WorldMove = FRotator(0.f, Yaw, 0.f).RotateVector(Move.GetSafeNormal());
        Location += WorldMove * Speed * DeltaSeconds;
    }
    SetActorLocationAndRotation(Location, FRotator(Pitch, Yaw, 0.f));
}

void AFactoryStreamActor::PushFrame()
{
    if (!Producer.IsValid() || !RenderTarget || !RenderTarget->GetRenderTargetResource())
    {
        return;
    }
    const FTextureRHIRef& Texture = RenderTarget->GetRenderTargetResource()->GetRenderTargetTexture();
    if (!Texture.IsValid())
    {
        return;
    }
    Producer->PushFrame(FPixelCaptureInputFrameRHI(Texture, MakeShared<FPixelCaptureUserData>()));
}

void AFactoryStreamActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bStreamReady)
    {
        return;
    }
    MoveCamera(DeltaSeconds);
    PushFrame();
}

void AFactoryStreamActor::Destroyed()
{
    if (Streamer.IsValid())
    {
        Streamer->StopStreaming();
    }
    InputHandler.Reset();
    Producer.Reset();
    Streamer.Reset();
    PressedKeys.Empty();
    bStreamReady = false;
    Super::Destroyed();
}
