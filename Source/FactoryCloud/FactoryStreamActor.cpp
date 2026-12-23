// 单实例多路的核心实现：每路工位 = SceneCapture + RenderTarget + VideoProducer + Streamer + 输入处理器。
// 通过覆盖默认 InputHandler 的消息处理器，把该浏览器的键鼠只路由到本路相机。
#include "FactoryStreamActor.h"
// 后管命令经 Command=51 到达后，交给协调器的白名单执行。
#include "FactoryCommandDispatcher.h"
#include "FactoryStreamCoordinator.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "IPixelStreaming2Module.h"
#include "IPixelStreaming2Streamer.h"
#include "IPixelStreaming2VideoProducer.h"
#include "IPixelStreaming2InputHandler.h"
#include "PixelStreaming2VideoProducers.h"
#include "Serialization/MemoryReader.h"

namespace
{
    // 键码来自官方前端 KeyboardController.ts / KeyCodes.ts 的 JS legacy keyCode 表。
    // Official Pixel Streaming frontend "to streamer" key codes (KeyboardController.ts / KeyCodes.ts).
    constexpr uint8 KeyCodeW = 87;
    constexpr uint8 KeyCodeA = 65;
    constexpr uint8 KeyCodeS = 83;
    constexpr uint8 KeyCodeD = 68;
    constexpr uint8 KeyCodeQ = 81;
    constexpr uint8 KeyCodeE = 69;
    constexpr uint8 KeyCodeShift = 16;
    constexpr uint8 KeyCodeRightShift = 253;

    // 空处理器：吃掉其余输入消息，避免它们落进本地 viewport 的玩家控制器。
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

// 建立一路独立流：采集目标 → 编码视频源 → streamer → 输入分流 → 连接信令。
bool AFactoryStreamActor::SetupStream(const FString& InStreamId, const FString& InSignallingUrl, int32 Width, int32 Height, int32 Fps, const FVector& SpawnLocation, const FRotator& SpawnRotation, TWeakObjectPtr<AFactoryStreamCoordinator> InCoordinator)
{
    StreamId = InStreamId;
    Coordinator = InCoordinator;
    FrameWidth = Width;
    FrameHeight = Height;
    Yaw = SpawnRotation.Yaw;
    Pitch = SpawnRotation.Pitch;
    SetActorLocationAndRotation(SpawnLocation, FRotator(Pitch, Yaw, 0.f));

    // 每路独立的渲染目标，尺寸与推流分辨率一致。
    RenderTarget = NewObject<UTextureRenderTarget2D>(this);
    RenderTarget->InitAutoFormat(Width, Height);
    RenderTarget->UpdateResourceImmediate(true);

    // SceneCapture 每帧把本路相机看到的世界画进上面的 RT。
    Capture = NewObject<USceneCaptureComponent2D>(this);
    Capture->SetupAttachment(RootComponent);
    Capture->RegisterComponent();
    Capture->TextureTarget = RenderTarget;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    Capture->bCaptureEveryFrame = true;
    Capture->bCaptureOnMovement = false;
    Capture->FOVAngle = 90.f;

    IPixelStreaming2Module& Module = IPixelStreaming2Module::Get();
    // 用公共 API 在同一进程内创建第二个、第三个…… streamer（官方默认只有一个）。
    Streamer = Module.CreateStreamer(StreamId, TOptional<FString>());
    if (!Streamer.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryStream %s] CreateStreamer failed"), *StreamId);
        return false;
    }

    // 把 RT 直接绑定为视频源，PS2 管线负责 H.264 编码与 WebRTC 发送。
    Producer = UE::PixelStreaming2::CreateVideoProducerRenderTarget(RenderTarget);
    if (!Producer.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryStream %s] CreateVideoProducer failed"), *StreamId);
        IPixelStreaming2Module::Get().DeleteStreamer(Streamer);
        Streamer.Reset();
        return false;
    }

    Streamer->SetVideoProducer(Producer);
    Streamer->SetStreamFPS(Fps);
    Streamer->SetConnectionURL(InSignallingUrl);

    // 取该 streamer 专属的输入处理器；不同 streamer 的消息天然隔离。
    InputHandler = Streamer->GetInputHandler().Pin();
    if (!InputHandler.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryStream %s] streamer has no input handler"), *StreamId);
        IPixelStreaming2Module::Get().DeleteStreamer(Streamer);
        Producer.Reset();
        Streamer.Reset();
        return false;
    }

    // 覆盖默认处理器：只解析 KeyDown/KeyUp/MouseMove，字节布局与官方前端小端协议一致。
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

    // 其余键鼠/命令消息全部吞掉，避免进入本地 viewport。
    InputHandler->RegisterMessageHandler(TEXT("KeyPress"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseEnter"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseLeave"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseDown"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseUp"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseWheel"), &ReadNothing);
    InputHandler->RegisterMessageHandler(TEXT("MouseDouble"), &ReadNothing);
    // 后管命令：按官方 Command=51 [string] 解出 JSON，交给协调器白名单执行。
    InputHandler->RegisterMessageHandler(TEXT("Command"), [this](FString, FMemoryReader Message)
    {
        FString Descriptor;
        Message << Descriptor;
        TSharedPtr<FJsonObject> Command;
        FString Error;
        if (!FFactoryCommandDispatcher::Parse(Descriptor, Command, Error))
        {
            UE_LOG(LogTemp, Warning, TEXT("[FactoryCommand] ERROR: %s"), *Error);
            return;
        }
        AFactoryStreamCoordinator* C = Coordinator.Pin().Get();
        if (!C || !C->ExecuteCommand(Command, Error))
        {
            UE_LOG(LogTemp, Warning, TEXT("[FactoryCommand] ERROR: %s"), *Error);
        }
    });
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

// 鼠标增量只改本路 Yaw/Pitch，不影响其他工位。
void AFactoryStreamActor::HandleMouseDelta(int16 DeltaX, int16 DeltaY)
{
    const float Sensitivity = 0.15f;
    Yaw += static_cast<float>(DeltaX) * Sensitivity;
    Pitch = FMath::Clamp(Pitch - static_cast<float>(DeltaY) * Sensitivity, -80.f, 80.f);
}

// 运行时 setCamera/resetCamera 改完 Actor 后同步角度，防止下一次鼠标增量跳变。
void AFactoryStreamActor::SyncAngles(float InPitch, float InYaw)
{
    Pitch = InPitch;
    Yaw = InYaw;
}

// 每帧按本路按下键集合移动相机：WASD 平移、Q/E 升降、Shift 加速。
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

// 只需更新相机；视频帧由 RT producer 自动推送，无需手工 PushFrame。
void AFactoryStreamActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bStreamReady)
    {
        return;
    }
    MoveCamera(DeltaSeconds);
}

// 收尾：停流并删除 streamer，防止留下悬挂的弱指针与占用中的 StreamId。
void AFactoryStreamActor::Destroyed()
{
    bStreamReady = false;
    PressedKeys.Empty();

    if (Streamer.IsValid())
    {
        Streamer->StopStreaming();
        IPixelStreaming2Module& Module = IPixelStreaming2Module::Get();
        if (Module.FindStreamer(StreamId) == Streamer)
        {
            Module.DeleteStreamer(Streamer);
        }
    }

    InputHandler.Reset();
    Producer.Reset();
    Streamer.Reset();
    Super::Destroyed();
}
