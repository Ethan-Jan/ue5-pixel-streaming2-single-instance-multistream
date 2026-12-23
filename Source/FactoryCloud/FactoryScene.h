#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FactoryScene.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** 程序化生成的占位厂区：基础几何体 + 所有工位共享的设备动画。 */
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

    /** 按组件 tag 开关某类设备/建筑，供后管 setSceneVisible 使用。 */
    void SetGroupVisible(const FName& Tag, bool bVisible);

private:
    // 以下数组记录需要逐帧驱动的旋转部件与滑动托盘，属于共享 World 状态。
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

    // Tag 标记几何体类别，后管据此分组隐藏/显示，不影响共享动画状态。
    UStaticMeshComponent* AddShape(UStaticMesh* Mesh, const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color, const FName& Tag);
    void AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color);
    void AddMachine(const FVector& BaseMeters, float SpinDegPerSec, const FLinearColor& Color);
    void AddConveyor(const FVector& BaseMeters, const FLinearColor& Color);
};
