#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FactoryGameMode.generated.h"

// GameMode：开局生成共享厂区场景、多路流协调器与光照；本地玩家不产出画面。
UCLASS()
class FACTORYCLOUD_API AFactoryGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFactoryGameMode();

    virtual void StartPlay() override;
};
