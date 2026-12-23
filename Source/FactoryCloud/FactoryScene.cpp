// 厂区场景实现：全部用引擎自带基础几何体（Cube/Cylinder）程序化搭建，不依赖美术资产。
// 场景只有一份，N 路 streamer 通过各自的 SceneCapture 观察同一个 World。
#include "FactoryScene.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // 尺寸参数以米为单位，AddShape 内统一乘 MetersToCm 转成 UE 的厘米。
    constexpr float MetersToCm = 100.f;

    const FLinearColor GroundColor(0.09f, 0.11f, 0.13f);
    const FLinearColor RoadColor(0.16f, 0.17f, 0.19f);
    const FLinearColor HallColor(0.62f, 0.66f, 0.70f);
    const FLinearColor HallColorAlt(0.48f, 0.55f, 0.62f);
    const FLinearColor MachineColor(0.22f, 0.48f, 0.85f);
    const FLinearColor MachineColorAlt(0.85f, 0.52f, 0.18f);
    const FLinearColor ConveyorColor(0.30f, 0.32f, 0.36f);
    const FLinearColor TankColor(0.72f, 0.74f, 0.76f);
}

// 构造函数加载引擎自带网格与基础材质，供 BuildScene 复用。
AFactorySceneActor::AFactorySceneActor()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    RootComponent = SceneRoot;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeFinder.Succeeded())
    {
        CubeMesh = CubeFinder.Object;
    }
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderFinder.Succeeded())
    {
        CylinderMesh = CylinderFinder.Object;
    }
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded())
    {
        BasicMaterial = MatFinder.Object;
    }
}

void AFactorySceneActor::BeginPlay()
{
    Super::BeginPlay();
    BuildScene();
}

// 编辑器里放置/加载 Actor 时即构建场景，使 Play 前就能在视口看到厂区。
void AFactorySceneActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
#if WITH_EDITOR
    BuildScene();
#endif
}

// 只构建一次；地面、道路、厂房、储罐、设备与传送带按固定布局生成。
void AFactorySceneActor::BuildScene()
{
    if (bSceneBuilt)
    {
        return;
    }
    bSceneBuilt = true;

    // 地面与十字道路：归到 Ground 组。
    AddShape(CubeMesh, FVector(0.f, 0.f, -0.1f), FVector(120.f, 80.f, 0.2f), GroundColor, TEXT("Ground"));
    AddShape(CubeMesh, FVector(0.f, 0.f, 0.02f), FVector(120.f, 6.f, 0.04f), RoadColor, TEXT("Ground"));
    AddShape(CubeMesh, FVector(0.f, 0.f, 0.02f), FVector(6.f, 80.f, 0.04f), RoadColor, TEXT("Ground"));

    // 五栋厂房体块。
    AddBuilding(FVector(-38.f, -22.f, 5.f), FVector(26.f, 16.f, 10.f), HallColor);
    AddBuilding(FVector(-38.f, 22.f, 4.f), FVector(26.f, 14.f, 8.f), HallColorAlt);
    AddBuilding(FVector(32.f, -24.f, 4.5f), FVector(22.f, 16.f, 9.f), HallColorAlt);
    AddBuilding(FVector(34.f, 24.f, 3.5f), FVector(20.f, 12.f, 7.f), HallColor);
    AddBuilding(FVector(0.f, 36.f, 3.f), FVector(14.f, 8.f, 6.f), HallColor);

    // 三个储罐：归到 Tank 组。
    AddShape(CylinderMesh, FVector(-12.f, -30.f, 3.f), FVector(6.f, 6.f, 6.f), TankColor, TEXT("Tank"));
    AddShape(CylinderMesh, FVector(-2.f, -30.f, 3.f), FVector(6.f, 6.f, 6.f), TankColor, TEXT("Tank"));
    AddShape(CylinderMesh, FVector(8.f, -30.f, 3.f), FVector(6.f, 6.f, 6.f), TankColor, TEXT("Tank"));

    // 六台带旋转顶部的设备：属于共享世界状态，所有工位看到同一动画。
    AddMachine(FVector(-14.f, -12.f, 0.f), 90.f, MachineColor);
    AddMachine(FVector(-14.f, -6.f, 0.f), -120.f, MachineColorAlt);
    AddMachine(FVector(-14.f, 12.f, 0.f), 60.f, MachineColor);
    AddMachine(FVector(14.f, -12.f, 0.f), -75.f, MachineColorAlt);
    AddMachine(FVector(14.f, -6.f, 0.f), 110.f, MachineColor);
    AddMachine(FVector(14.f, 12.f, 0.f), -95.f, MachineColorAlt);

    // 两条传送带，各带三个往复滑动的托盘。
    AddConveyor(FVector(-30.f, 0.f, 0.f), ConveyorColor);
    AddConveyor(FVector(30.f, 0.f, 0.f), ConveyorColor);
}

// 逐帧驱动旋转与滑动动画；因为共享 World，所有 streamer 采集到的状态一致。
void AFactorySceneActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    for (int32 Index = 0; Index < SpinParts.Num(); ++Index)
    {
        if (UStaticMeshComponent* Part = SpinParts[Index])
        {
            Part->AddLocalRotation(FRotator(0.f, SpinSpeeds[Index] * DeltaSeconds, 0.f));
        }
    }

    const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
    for (int32 Index = 0; Index < SlideParts.Num(); ++Index)
    {
        if (UStaticMeshComponent* Part = SlideParts[Index])
        {
            const float Offset = FMath::Sin(Time * 0.6f + SlidePhases[Index]) * 600.f;
            Part->SetWorldLocation(SlideOrigins[Index] + FVector(Offset, 0.f, 0.f));
        }
    }
}

// 创建一个可移动的静态网格体，用动态材质实例着色并打上分组 tag（不修改共享母材质）。
UStaticMeshComponent* AFactorySceneActor::AddShape(UStaticMesh* Mesh, const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color, const FName& Tag)
{
    UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(this);
    Shape->SetFlags(RF_Transient);
    Shape->SetMobility(EComponentMobility::Movable);
    Shape->SetupAttachment(SceneRoot);
    if (Mesh)
    {
        Shape->SetStaticMesh(Mesh);
    }
    if (BasicMaterial)
    {
        UMaterialInstanceDynamic* Tint = UMaterialInstanceDynamic::Create(BasicMaterial, this);
        if (Tint)
        {
            Tint->SetVectorParameterValue(TEXT("Color"), Color);
            Shape->SetMaterial(0, Tint);
        }
    }
    // 只有带该 tag 的组件会被 SetGroupVisible 切换。
    Shape->ComponentTags.Add(Tag);
    Shape->RegisterComponent();
    Shape->SetWorldLocation(CenterMeters * MetersToCm);
    Shape->SetWorldScale3D(SizeMeters);
    return Shape;
}

void AFactorySceneActor::AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color)
{
    AddShape(CubeMesh, CenterMeters, SizeMeters, Color, TEXT("Building"));
    // 屋顶条带让远处也能分辨厂房轮廓。
    AddShape(CubeMesh, CenterMeters + FVector(0.f, 0.f, SizeMeters.Z * 0.5f + 0.3f), FVector(SizeMeters.X * 0.9f, SizeMeters.Y * 0.9f, 0.6f), HallColorAlt, TEXT("Building"));
}

// 设备 = 底座 + 顶部旋转件；旋转件登记到 SpinParts 供 Tick 驱动。
void AFactorySceneActor::AddMachine(const FVector& BaseMeters, float SpinDegPerSec, const FLinearColor& Color)
{
    AddShape(CubeMesh, BaseMeters + FVector(0.f, 0.f, 1.f), FVector(2.4f, 2.4f, 2.f), Color, TEXT("Machine"));
    UStaticMeshComponent* Top = AddShape(CubeMesh, BaseMeters + FVector(0.f, 0.f, 2.8f), FVector(1.4f, 1.4f, 1.4f), TankColor, TEXT("Machine"));
    SpinParts.Add(Top);
    SpinSpeeds.Add(SpinDegPerSec);
}

// 传送带 = 长条底座 + 三个托盘；托盘登记到 SlideParts 供 Tick 做正弦往复。
void AFactorySceneActor::AddConveyor(const FVector& BaseMeters, const FLinearColor& Color)
{
    AddShape(CubeMesh, BaseMeters + FVector(0.f, 0.f, 0.8f), FVector(14.f, 1.6f, 1.6f), Color, TEXT("Conveyor"));
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FVector PalletMeters = BaseMeters + FVector(-5.f + Index * 5.f, 0.f, 1.9f);
        UStaticMeshComponent* Pallet = AddShape(CubeMesh, PalletMeters, FVector(1.6f, 1.6f, 0.6f), MachineColorAlt, TEXT("Conveyor"));
        SlideParts.Add(Pallet);
        SlideOrigins.Add(PalletMeters * MetersToCm);
        SlidePhases.Add(Index * 2.1f);
    }
}

// 只切换本 Actor 下的静态网格组件，不影响其他工位与 streamer。
void AFactorySceneActor::SetGroupVisible(const FName& Tag, bool bVisible)
{
    TInlineComponentArray<UStaticMeshComponent*> Components(this);
    GetComponents(Components);
    for (UStaticMeshComponent* Component : Components)
    {
        if (Component && Component->ComponentHasTag(Tag))
        {
            Component->SetVisibility(bVisible);
        }
    }
}
