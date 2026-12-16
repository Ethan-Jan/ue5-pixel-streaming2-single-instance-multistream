#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FactoryGameMode.generated.h"

UCLASS()
class FACTORYCLOUD_API AFactoryGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFactoryGameMode();

    virtual void StartPlay() override;
};
