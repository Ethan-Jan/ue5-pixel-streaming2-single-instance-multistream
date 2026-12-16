#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryScene.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class FACTORYCLOUD_API AFactorySceneActor : public AActor
{
    GENERATED_BODY()

public:
    AFactorySceneActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BasicMaterial;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> SpinParts;

    TArray<float> SpinSpeeds;

    UStaticMeshComponent* AddBox(const FVector& CenterMeters, const FVector& SizeMeters);
    void AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters);
    void AddMachine(const FVector& BaseMeters, float SpinDegPerSec);
};
