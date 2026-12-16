#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryStreamActor.generated.h"

class IPixelStreaming2InputHandler;
class IPixelStreaming2Streamer;
class IPixelStreaming2VideoProducer;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** One browser slot: its own scene capture, its own PS2 streamer and its own camera. */
UCLASS()
class FACTORYCLOUD_API AFactoryStreamActor : public AActor
{
    GENERATED_BODY()

public:
    AFactoryStreamActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void Destroyed() override;

    /** Creates the capture target, registers a PS2 streamer and installs input handlers. */
    bool SetupStream(const FString& InStreamId, const FString& InSignallingUrl, int32 Width, int32 Height, int32 Fps, const FVector& SpawnLocation, const FRotator& SpawnRotation);

    void HandleKeyDown(uint8 KeyCode, bool bRepeat);
    void HandleKeyUp(uint8 KeyCode);
    void HandleMouseDelta(int16 DeltaX, int16 DeltaY);

    const FString& GetStreamId() const { return StreamId; }

private:
    UPROPERTY()
    TObjectPtr<USceneCaptureComponent2D> Capture;

    UPROPERTY()
    TObjectPtr<UTextureRenderTarget2D> RenderTarget;

    TSharedPtr<IPixelStreaming2Streamer> Streamer;
    TSharedPtr<IPixelStreaming2VideoProducer> Producer;
    TSharedPtr<IPixelStreaming2InputHandler> InputHandler;

    FString StreamId;
    TSet<uint8> PressedKeys;
    float Yaw = 0.f;
    float Pitch = 0.f;
    int32 FrameWidth = 1280;
    int32 FrameHeight = 720;
    bool bStreamReady = false;

    void MoveCamera(float DeltaSeconds);
    void PushFrame();
};
