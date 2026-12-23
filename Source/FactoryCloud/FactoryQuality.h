#pragma once

#include "CoreMinimal.h"

class UWorld;

/** 画质命令：GameMode 启动与后管运行时共用同一组 GEngine->Exec。 */
namespace FactoryQuality
{
    void Apply(UWorld* World, const FString& Quality, int32 Fps);
}
