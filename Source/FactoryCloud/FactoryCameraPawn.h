#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "FactoryCameraPawn.generated.h"

class UCameraComponent;

UCLASS()
class FACTORYCLOUD_API AFactoryCameraPawn : public APawn
{
    GENERATED_BODY()

public:
    AFactoryCameraPawn();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> Camera;

    float Yaw = 0.f;
    float Pitch = 0.f;
};
