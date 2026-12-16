#include "FactoryStreamCoordinator.h"
#include "FactoryStreamActor.h"
#include "IPixelStreaming2Module.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"

namespace
{
    FString GetFactoryValue(const TCHAR* Key, const FString& DefaultValue)
    {
        FString Value;
        if (FParse::Value(FCommandLine::Get(), Key, Value))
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
}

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
        return;
    }
    bAttempted = true;
    StartSessions();
}

void AFactoryStreamCoordinator::StartSessions()
{
    IPixelStreaming2Module& Module = IPixelStreaming2Module::Get();

    // Remove the plugin's auto-created internal streamer(s) so our slots own all streams.
    const TArray<FString> ExistingStreamers = Module.GetStreamerIds();
    for (const FString& ExistingId : ExistingStreamers)
    {
        Module.DeleteStreamer(ExistingId);
        UE_LOG(LogTemp, Display, TEXT("[FactoryMultiStream] removed startup streamer '%s'"), *ExistingId);
    }

    const int32 StreamCount = FMath::Clamp(GetFactoryInt(TEXT("FactoryStreams="), 3), 1, 8);
    const int32 Width = FMath::Clamp(GetFactoryInt(TEXT("FactoryResX="), 1280), 320, 3840);
    const int32 Height = FMath::Clamp(GetFactoryInt(TEXT("FactoryResY="), 720), 240, 2160);
    const int32 Fps = FMath::Clamp(GetFactoryInt(TEXT("FactoryFps="), 30), 1, 120);
    const FString SignallingUrl = GetFactoryValue(TEXT("FactorySignallingURL="), Module.GetDefaultConnectionURL());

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

    for (int32 Index = 0; Index < StreamCount; ++Index)
    {
        const FString StreamId = FString::Printf(TEXT("s%d"), Index + 1);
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
