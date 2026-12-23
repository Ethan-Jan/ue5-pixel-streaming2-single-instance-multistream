// 多路流的编排层：解析启动参数、清掉插件自带 streamer、创建 N 个工位 actor。
#include "FactoryStreamCoordinator.h"
#include "FactoryStreamActor.h"
// 运行时命令需要画质、场景 Actor 与 JSON 载荷的公共接口。
#include "FactoryQuality.h"
#include "FactoryScene.h"
#include "Dom/JsonObject.h"
#include "Kismet/GameplayStatics.h"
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

    // 解析 -FactorySpawnPoints=x,y,z|x,y,z...；缺省回落到 8 个预设位置。
    TArray<FVector> ParseSpawnPoints(const FString& Value, int32 Needed)
    {
        TArray<FVector> Points;
        TArray<FString> Parts;
        Value.ParseIntoArray(Parts, TEXT("|"), true);
        for (const FString& Part : Parts)
        {
            TArray<FString> Numbers;
            Part.ParseIntoArray(Numbers, TEXT(","), true);
            if (Numbers.Num() != 3) { continue; }
            const FVector P(FCString::Atof(*Numbers[0]), FCString::Atof(*Numbers[1]), FCString::Atof(*Numbers[2]));
            if (P.ContainsNaN()) { continue; }
            Points.Add(P);
        }
        if (Points.Num() < Needed)
        {
            const FVector Defaults[] = {
                FVector(-2600.f,-3400.f,1500.f), FVector(0.f,-3800.f,1300.f),
                FVector(2600.f,-3400.f,1500.f), FVector(-3400.f,0.f,1200.f),
                FVector(3400.f,0.f,1200.f), FVector(-2600.f,3400.f,1500.f),
                FVector(0.f,3800.f,1300.f), FVector(2600.f,3400.f,1500.f)
            };
            Points.Empty();
            for (const FVector& D : Defaults) { Points.Add(D); }
        }
        return Points;
    }

    FVector ParseLookAt(const FString& Value)
    {
        TArray<FString> Numbers;
        Value.ParseIntoArray(Numbers, TEXT(","), true);
        if (Numbers.Num() == 3)
        {
            const FVector P(FCString::Atof(*Numbers[0]), FCString::Atof(*Numbers[1]), FCString::Atof(*Numbers[2]));
            if (!P.ContainsNaN()) { return P; }
        }
        return FVector(0.f, 0.f, 300.f);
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

    StreamCount = FMath::Clamp(GetFactoryInt(TEXT("FactoryStreams="), 3), 1, 8);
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

    // 出生点与朝向中心来自启动参数；逗号是坐标分隔符，需关闭 FParse::Value 的逗号截断。
    const TArray<FVector> SpawnLocations = ParseSpawnPoints(GetFactoryValue(TEXT("FactorySpawnPoints="), TEXT(""), false), StreamCount);
    const FVector LookAtCenter = ParseLookAt(GetFactoryValue(TEXT("FactoryLookAt="), TEXT("0,0,300"), false));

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
        const FRotator LookAt = (LookAtCenter - Location).Rotation();

        AFactoryStreamActor* Session = World->SpawnActor<AFactoryStreamActor>(AFactoryStreamActor::StaticClass(), Location, FRotator::ZeroRotator, Params);
        if (!Session)
        {
            UE_LOG(LogTemp, Error, TEXT("[FactoryMultiStream] failed to spawn stream actor for %s"), *StreamId);
            continue;
        }
        if (!Session->SetupStream(StreamId, SignallingUrl, Width, Height, Fps, Location, LookAt, this))
        {
            Session->Destroy();
            continue;
        }
        Sessions.Add(Session);
    }
    UE_LOG(LogTemp, Display, TEXT("[FactoryMultiStream] %d/%d independent streams active on %s"), Sessions.Num(), StreamCount, *SignallingUrl);
}

// 命令由某一路 streamer 的 InputHandler 到达，但可按 streamId 精确指向任意工位。
bool AFactoryStreamCoordinator::ExecuteCommand(const TSharedPtr<FJsonObject>& Command, FString& OutError)
{
    FString Cmd;
    Command->TryGetStringField(TEXT("cmd"), Cmd);
    AFactoryStreamActor* Target = nullptr;
    FString TargetId;
    if (Command->TryGetStringField(TEXT("streamId"), TargetId))
    {
        for (AFactoryStreamActor* Session : Sessions)
        {
            if (Session && Session->GetStreamId() == TargetId) { Target = Session; break; }
        }
        if (!Target) { OutError = TEXT("unknown streamId"); return false; }
    }

    if (Cmd == TEXT("setCamera"))
    {
        const TArray<TSharedPtr<FJsonValue>>* Loc = nullptr; const TArray<TSharedPtr<FJsonValue>>* Rot = nullptr;
        if (!Target || !Command->TryGetArrayField(TEXT("location"), Loc) || !Command->TryGetArrayField(TEXT("rotation"), Rot) || !Loc || !Rot || Loc->Num() != 3 || Rot->Num() != 3)
        { OutError = TEXT("setCamera needs streamId/location/rotation"); return false; }
        // 逐元素校验类型与有限性：AsNumber 会把字符串/布尔/对象静默当成数字取值。
        const TArray<TSharedPtr<FJsonValue>>* Vectors[] = { Loc, Rot };
        for (const TArray<TSharedPtr<FJsonValue>>* Vector : Vectors)
        {
            for (const TSharedPtr<FJsonValue>& Value : *Vector)
            {
                if (!Value.IsValid() || Value->Type != EJson::Number || !FMath::IsFinite(Value->AsNumber()))
                { OutError = TEXT("non-finite or non-numeric vector"); return false; }
            }
        }
        const FVector Location((*Loc)[0]->AsNumber(), (*Loc)[1]->AsNumber(), (*Loc)[2]->AsNumber());
        const FRotator Rotation((*Rot)[0]->AsNumber(), (*Rot)[1]->AsNumber(), (*Rot)[2]->AsNumber());
        double Fov = 0.0;
        // fov 一旦出现就必须是有限数值，类型错误不能静默忽略。
        if (Command->HasField(TEXT("fov")))
        {
            if (!Command->TryGetNumberField(TEXT("fov"), Fov) || !FMath::IsFinite(Fov))
            { OutError = TEXT("non-finite or non-numeric fov"); return false; }
            if (Target->GetCapture())
            { Target->GetCapture()->FOVAngle = FMath::Clamp(static_cast<float>(Fov), 10.f, 170.f); }
        }
        Target->SetActorLocationAndRotation(Location, Rotation);
        Target->SyncAngles(Rotation.Pitch, Rotation.Yaw);
        return true;
    }
    if (Cmd == TEXT("resetCamera"))
    {
        if (!Target) { OutError = TEXT("resetCamera needs streamId"); return false; }
        const int32 Index = Sessions.Find(Target);
        // 与 StartSessions 用同一组参数，保证复位回到配置的出生点。
        const FVector Location = ParseSpawnPoints(GetFactoryValue(TEXT("FactorySpawnPoints="), TEXT(""), false), StreamCount)[Index];
        const FRotator LookAt = (ParseLookAt(GetFactoryValue(TEXT("FactoryLookAt="), TEXT("0,0,300"), false)) - Location).Rotation();
        Target->SetActorLocationAndRotation(Location, LookAt);
        Target->SyncAngles(LookAt.Pitch, LookAt.Yaw);
        return true;
    }
    if (Cmd == TEXT("setQuality"))
    {
        FString Quality;
        if (!Command->TryGetStringField(TEXT("quality"), Quality) || (Quality != TEXT("Low") && Quality != TEXT("Medium")))
        { OutError = TEXT("quality must be Low or Medium"); return false; }
        FactoryQuality::Apply(GetWorld(), Quality, FMath::Clamp(GetFactoryInt(TEXT("FactoryFps="), 30), 1, 120));
        return true;
    }
    if (Cmd == TEXT("setSceneVisible"))
    {
        FString Tag; bool bVisible = false;
        if (!Command->TryGetStringField(TEXT("tag"), Tag) || !Command->TryGetBoolField(TEXT("visible"), bVisible))
        { OutError = TEXT("setSceneVisible needs tag/visible"); return false; }
        // 只接受 FactoryScene.cpp 实际打上的分组；未知 tag 不能静默成功并污染引擎名称表。
        static const FString ValidTags[] = { TEXT("Ground"), TEXT("Building"), TEXT("Tank"), TEXT("Machine"), TEXT("Conveyor") };
        bool bKnownTag = false;
        for (const FString& Valid : ValidTags)
        {
            if (Tag == Valid) { bKnownTag = true; break; }
        }
        if (!bKnownTag)
        { OutError = TEXT("unknown tag"); return false; }
        if (AFactorySceneActor* Scene = Cast<AFactorySceneActor>(UGameplayStatics::GetActorOfClass(GetWorld(), AFactorySceneActor::StaticClass())))
        { Scene->SetGroupVisible(FName(*Tag), bVisible); return true; }
        OutError = TEXT("scene actor not found"); return false;
    }
    OutError = TEXT("unknown cmd");
    return false;
}
