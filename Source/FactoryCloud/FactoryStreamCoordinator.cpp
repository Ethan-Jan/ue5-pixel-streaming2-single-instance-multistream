// 多路流的编排层：解析启动参数、清掉插件自带 streamer、创建 N 个工位 actor。
#include "FactoryStreamCoordinator.h"
#include "FactoryStreamActor.h"
#include "IPixelStreaming2Module.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"

namespace
{
    // 命令行参数解析：StreamId 列表要求数量精确、无重复、只含字母数字/下划线/连字符。
    // 解析逗号分隔的 -FactoryStreamIds；任何不合法都返回空数组让上层报错。
    TArray<FString> ParseStreamIds(const FString& Value, int32 ExpectedCount)
    {
        TArray<FString> Ids;
        const TCHAR* Chars = *Value;
        const int32 Length = Value.Len();
        int32 Start = 0;
        for (int32 Index = 0; Index <= Length; ++Index)
        {
            if (Index != Length && Chars[Index] != TCHAR(','))
            {
                continue;
            }
            if (Index > Start)
            {
                Ids.Add(Value.Mid(Start, Index - Start));
            }
            Start = Index + 1;
        }

        TSet<FString> UniqueIds(Ids);
        if (Ids.Num() != ExpectedCount || UniqueIds.Num() != Ids.Num())
        {
            return TArray<FString>();
        }
        for (const FString& Id : Ids)
        {
            bool bValid = Id.Len() > 0;
            for (const TCHAR Char : Id)
            {
                if (!FChar::IsAlnum(Char) && Char != TCHAR('_') && Char != TCHAR('-'))
                {
                    bValid = false;
                    break;
                }
            }
            if (!bValid)
            {
                return TArray<FString>();
            }
        }
        return Ids;
    }

    FString GetFactoryValue(const TCHAR* Key, const FString& DefaultValue, bool bStopOnSeparator = true)
    {
        FString Value;
        if (FParse::Value(FCommandLine::Get(), Key, Value, bStopOnSeparator))
        {
            return Value;
        }
        return DefaultValue;
    }

    int32 GetFactoryInt(const TCHAR* Key, int32 DefaultValue)
    {
        int32 Value = DefaultValue;
        FParse::Value(FCommandLine::Get(), Key, Value);
        return Value;
    }
}

AFactoryStreamCoordinator::AFactoryStreamCoordinator()
{
    PrimaryActorTick.bCanEverTick = true;
    WaitStarted = FPlatformTime::Seconds();
}

// PS2 模块就绪后再动手；30 秒未就绪明确报错，避免无声无流。
void AFactoryStreamCoordinator::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bAttempted)
    {
        return;
    }
    if (!FModuleManager::Get().IsModuleLoaded(TEXT("PixelStreaming2")))
    {
        return;
    }
    if (!IPixelStreaming2Module::Get().IsReady())
    {
        if (FPlatformTime::Seconds() - WaitStarted > 30.0)
        {
            bAttempted = true;
            UE_LOG(LogTemp, Error, TEXT("[FactoryMultiStream] PixelStreaming2 did not become ready within 30s; no streams created"));
        }
        return;
    }
    bAttempted = true;
    StartSessions();
}

// 真正建流：一个进程内注册 N 个 StreamId，全部连到同一个信令端口。
void AFactoryStreamCoordinator::StartSessions()
{
    IPixelStreaming2Module& Module = IPixelStreaming2Module::Get();

    // 删除插件启动自带的 streamer，让所有流都由我们配置的工位槽位持有。
    const TArray<FString> ExistingStreamers = Module.GetStreamerIds();
    for (const FString& ExistingId : ExistingStreamers)
    {
        Module.DeleteStreamer(ExistingId);
        UE_LOG(LogTemp, Display, TEXT("[FactoryMultiStream] removed startup streamer '%s'"), *ExistingId);
    }

    const int32 StreamCount = FMath::Clamp(GetFactoryInt(TEXT("FactoryStreams="), 3), 1, 8);
    TArray<FString> StreamIds = ParseStreamIds(GetFactoryValue(TEXT("FactoryStreamIds="), TEXT(""), false), StreamCount);
    if (StreamIds.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryMultiStream] invalid or missing -FactoryStreamIds; expected %d unique ids"), StreamCount);
        return;
    }
    const int32 Width = FMath::Clamp(GetFactoryInt(TEXT("FactoryResX="), 1280), 320, 3840);
    const int32 Height = FMath::Clamp(GetFactoryInt(TEXT("FactoryResY="), 720), 240, 2160);
    const int32 Fps = FMath::Clamp(GetFactoryInt(TEXT("FactoryFps="), 30), 1, 120);
    const FString SignallingUrl = GetFactoryValue(TEXT("FactorySignallingURL="), Module.GetDefaultConnectionURL());

    // 八个预设出生点，供最多 8 路工位错开视角，朝向厂区中心。
    const FVector SpawnLocations[] = {
        FVector(-2600.f, -3400.f, 1500.f),
        FVector(0.f, -3800.f, 1300.f),
        FVector(2600.f, -3400.f, 1500.f),
        FVector(-3400.f, 0.f, 1200.f),
        FVector(3400.f, 0.f, 1200.f),
        FVector(-2600.f, 3400.f, 1500.f),
        FVector(0.f, 3800.f, 1300.f),
        FVector(2600.f, 3400.f, 1500.f)
    };

    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Error, TEXT("[FactoryMultiStream] no world; cannot create streams"));
        return;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    for (int32 Index = 0; Index < StreamIds.Num(); ++Index)
    {
        const FString& StreamId = StreamIds[Index];
        const FVector Location = SpawnLocations[Index];
        const FRotator LookAt = (FVector(0.f, 0.f, 300.f) - Location).Rotation();

        AFactoryStreamActor* Session = World->SpawnActor<AFactoryStreamActor>(AFactoryStreamActor::StaticClass(), Location, FRotator::ZeroRotator, Params);
        if (!Session)
        {
            UE_LOG(LogTemp, Error, TEXT("[FactoryMultiStream] failed to spawn stream actor for %s"), *StreamId);
            continue;
        }
        if (!Session->SetupStream(StreamId, SignallingUrl, Width, Height, Fps, Location, LookAt))
        {
            Session->Destroy();
            continue;
        }
        Sessions.Add(Session);
    }
    UE_LOG(LogTemp, Display, TEXT("[FactoryMultiStream] %d/%d independent streams active on %s"), Sessions.Num(), StreamCount, *SignallingUrl);
}
