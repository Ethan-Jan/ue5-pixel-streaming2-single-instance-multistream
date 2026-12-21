// GameMode 实现：应用画质/帧率命令行参数，生成共享场景、协调器与两盏动态平行光。
#include "FactoryGameMode.h"
#include "FactoryScene.h"
#include "FactoryStreamCoordinator.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AFactoryGameMode::AFactoryGameMode()
{
    // 画面由每路工位的 SceneCapture 产出，不依赖本地玩家的 Pawn。
}

// 读取 -Key=Value 形式的启动参数，缺省时返回默认值。
static FString GetFactoryArg(const TCHAR* Key, const FString& DefaultValue)
{
    FString Value;
    if (FParse::Value(FCommandLine::Get(), Key, Value))
    {
        return Value;
    }
    return DefaultValue;
}

// 画质与帧率：Low 档关闭阴影/后处理并降低屏幕百分比，避免多路采集时 GPU 过载。
static void ApplyQuality(UWorld* World)
{
    const FString Quality = GetFactoryArg(TEXT("FactoryQuality="), TEXT("Medium"));
    const int32 Fps = FMath::Clamp(FCString::Atoi(*GetFactoryArg(TEXT("FactoryFps="), TEXT("30"))), 1, 120);

    if (GEngine)
    {
        GEngine->Exec(World, *FString::Printf(TEXT("t.MaxFPS %d"), Fps));
        if (Quality.Equals(TEXT("Low"), ESearchCase::IgnoreCase))
        {
            GEngine->Exec(World, TEXT("r.ShadowQuality 0"));
            GEngine->Exec(World, TEXT("r.ScreenPercentage 60"));
            GEngine->Exec(World, TEXT("r.BloomQuality 0"));
            GEngine->Exec(World, TEXT("r.AmbientOcclusionLevels 0"));
        }
        else
        {
            GEngine->Exec(World, TEXT("r.ScreenPercentage 100"));
        }
    }
}

// 开局入口：只生成一个共享 World，N 路视角由协调器在同一 World 内创建。
void AFactoryGameMode::StartPlay()
{
    Super::StartPlay();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    ApplyQuality(World);

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    World->SpawnActor<AFactorySceneActor>(AFactorySceneActor::StaticClass(), FTransform::Identity, Params);
    World->SpawnActor<AFactoryStreamCoordinator>(AFactoryStreamCoordinator::StaticClass(), FTransform::Identity, Params);

    // 主光投射阴影、补光不投射阴影；均为可移动光源，避免烘焙光照依赖。
    const FTransform KeyTransform(FRotator(-50.f, 30.f, 0.f));
    if (ADirectionalLight* KeyLight = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), KeyTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        KeyLight->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        KeyLight->GetLightComponent()->SetIntensity(4.f);
        KeyLight->GetLightComponent()->SetCastShadows(true);
        KeyLight->FinishSpawning(KeyTransform);
    }

    const FTransform FillTransform(FRotator(-30.f, 210.f, 0.f));
    if (ADirectionalLight* FillLight = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), FillTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        FillLight->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        FillLight->GetLightComponent()->SetIntensity(1.5f);
        FillLight->GetLightComponent()->SetCastShadows(false);
        FillLight->FinishSpawning(FillTransform);
    }
}
