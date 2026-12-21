#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryStreamCoordinator.generated.h"

class AFactoryStreamActor;

/** 等待 Pixel Streaming 2 模块就绪，随后按工位槽位创建 N 路 streamer。 */
UCLASS()
class FACTORYCLOUD_API AFactoryStreamCoordinator : public AActor
{
    GENERATED_BODY()

public:
    AFactoryStreamCoordinator();

    virtual void Tick(float DeltaSeconds) override;

private:
    // 已创建的工位 actor 需要长期持有：PS2 模块内部用 TWeakPtr 保存 streamer。
    UPROPERTY()
    TArray<TObjectPtr<AFactoryStreamActor>> Sessions;

    bool bAttempted = false;
    double WaitStarted = 0.0;

    void StartSessions();
};
