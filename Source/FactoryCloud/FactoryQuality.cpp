// 画质与帧率：Low 关闭阴影/后处理并降低屏幕百分比，避免多路采集时 GPU 过载。
#include "FactoryQuality.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

void FactoryQuality::Apply(UWorld* World, const FString& Quality, int32 Fps)
{
    if (!GEngine) { return; }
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
