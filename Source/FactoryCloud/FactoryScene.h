#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryScene.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** Programmatically generated placeholder factory: geometry + shared animated machinery. */
UCLASS()
class FACTORYCLOUD_API AFactorySceneActor : public AActor
{
    GENERATED_BODY()

public:
    AFactorySceneActor();

    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;

    void BuildScene();

private:
    UPROPERTY()
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CylinderMesh;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> BasicMaterial;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> SpinParts;

    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> SlideParts;

    TArray<float> SpinSpeeds;
    TArray<FVector> SlideOrigins;
    TArray<float> SlidePhases;
    bool bSceneBuilt = false;

    UStaticMeshComponent* AddShape(UStaticMesh* Mesh, const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color);
    void AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color);
    void AddMachine(const FVector& BaseMeters, float SpinDegPerSec, const FLinearColor& Color);
    void AddConveyor(const FVector& BaseMeters, const FLinearColor& Color);
};
