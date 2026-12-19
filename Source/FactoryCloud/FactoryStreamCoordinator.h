#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryStreamCoordinator.generated.h"

class AFactoryStreamActor;

/** Waits for Pixel Streaming 2 to be ready, then creates one streamer per browser slot. */
UCLASS()
class FACTORYCLOUD_API AFactoryStreamCoordinator : public AActor
{
    GENERATED_BODY()

public:
    AFactoryStreamCoordinator();

    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY()
    TArray<TObjectPtr<AFactoryStreamActor>> Sessions;

    bool bAttempted = false;
    double WaitStarted = 0.0;

    void StartSessions();
};
