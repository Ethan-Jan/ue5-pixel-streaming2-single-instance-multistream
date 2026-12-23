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
        // 运行时 Low→Medium 必须恢复 Low 关闭的 cvar，否则留下阴影/泛光/AO 仍为 0 的半 Low 状态。
        GEngine->Exec(World, TEXT("r.ScreenPercentage 100"));
        GEngine->Exec(World, TEXT("r.ShadowQuality 3"));
        GEngine->Exec(World, TEXT("r.BloomQuality 5"));
        GEngine->Exec(World, TEXT("r.AmbientOcclusionLevels 3"));
    }
}
