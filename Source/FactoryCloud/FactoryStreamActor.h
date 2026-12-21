#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryStreamActor.generated.h"

class IPixelStreaming2InputHandler;
class IPixelStreaming2Streamer;
class IPixelStreaming2VideoProducer;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/** 一个浏览器工位：独占 SceneCapture、RenderTarget、PS2 streamer、视频源与相机状态。 */
UCLASS()
class FACTORYCLOUD_API AFactoryStreamActor : public AActor
{
    GENERATED_BODY()

public:
    AFactoryStreamActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void Destroyed() override;

    /** 创建采集目标、注册 PS2 streamer、绑定视频源并安装输入消息处理器。 */
    bool SetupStream(const FString& InStreamId, const FString& InSignallingUrl, int32 Width, int32 Height, int32 Fps, const FVector& SpawnLocation, const FRotator& SpawnRotation);

    void HandleKeyDown(uint8 KeyCode, bool bRepeat);
    void HandleKeyUp(uint8 KeyCode);
    void HandleMouseDelta(int16 DeltaX, int16 DeltaY);

    const FString& GetStreamId() const { return StreamId; }

private:
    // 采集与编码对象：每个工位一套，互不共享；RT 是该路 WebRTC 视频的唯一来源。
    UPROPERTY()
    TObjectPtr<USceneCaptureComponent2D> Capture;

    UPROPERTY()
    TObjectPtr<UTextureRenderTarget2D> RenderTarget;

    TSharedPtr<IPixelStreaming2Streamer> Streamer;
    TSharedPtr<IPixelStreaming2VideoProducer> Producer;
    TSharedPtr<IPixelStreaming2InputHandler> InputHandler;

    // 输入状态：按下键集合与本路相机角度，只由本工位 streamer 的消息驱动。
    FString StreamId;
    TSet<uint8> PressedKeys;
    float Yaw = 0.f;
    float Pitch = 0.f;
    int32 FrameWidth = 1280;
    int32 FrameHeight = 720;
    bool bStreamReady = false;

    void MoveCamera(float DeltaSeconds);
};
