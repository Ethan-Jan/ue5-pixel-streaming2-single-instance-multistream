#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryStreamCoordinator.generated.h"

class AFactoryStreamActor;
class FJsonObject;

/** 等待 Pixel Streaming 2 模块就绪，随后按工位槽位创建 N 路 streamer。 */
UCLASS()
class FACTORYCLOUD_API AFactoryStreamCoordinator : public AActor
{
    GENERATED_BODY()

public:
    AFactoryStreamCoordinator();

    virtual void Tick(float DeltaSeconds) override;

    /** 执行后管白名单命令；OutError 用于写 [FactoryCommand] ERROR 日志。 */
    bool ExecuteCommand(const TSharedPtr<FJsonObject>& Command, FString& OutError);

private:
    // 已创建的工位 actor 需要长期持有：PS2 模块内部用 TWeakPtr 保存 streamer。
    UPROPERTY()
    TArray<TObjectPtr<AFactoryStreamActor>> Sessions;

    bool bAttempted = false;
    double WaitStarted = 0.0;
    // 已配置路数：运行时命令复用它定位对应出生点。
    int32 StreamCount = 0;

    void StartSessions();
};
