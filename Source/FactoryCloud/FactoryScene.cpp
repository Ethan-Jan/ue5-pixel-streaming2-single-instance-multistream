#include "FactoryScene.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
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

void AFactorySceneActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
#if WITH_EDITOR
    BuildScene();
#endif
}

void AFactorySceneActor::BuildScene()
{
    if (bSceneBuilt)
    {
        return;
    }
    bSceneBuilt = true;

    // Ground and crossing roads.
    AddShape(CubeMesh, FVector(0.f, 0.f, -0.1f), FVector(120.f, 80.f, 0.2f), GroundColor);
    AddShape(CubeMesh, FVector(0.f, 0.f, 0.02f), FVector(120.f, 6.f, 0.04f), RoadColor);
    AddShape(CubeMesh, FVector(0.f, 0.f, 0.02f), FVector(6.f, 80.f, 0.04f), RoadColor);

    // Factory halls.
    AddBuilding(FVector(-38.f, -22.f, 5.f), FVector(26.f, 16.f, 10.f), HallColor);
    AddBuilding(FVector(-38.f, 22.f, 4.f), FVector(26.f, 14.f, 8.f), HallColorAlt);
    AddBuilding(FVector(32.f, -24.f, 4.5f), FVector(22.f, 16.f, 9.f), HallColorAlt);
    AddBuilding(FVector(34.f, 24.f, 3.5f), FVector(20.f, 12.f, 7.f), HallColor);
    AddBuilding(FVector(0.f, 36.f, 3.f), FVector(14.f, 8.f, 6.f), HallColor);

    // Storage tanks.
    AddShape(CylinderMesh, FVector(-12.f, -30.f, 3.f), FVector(6.f, 6.f, 6.f), TankColor);
    AddShape(CylinderMesh, FVector(-2.f, -30.f, 3.f), FVector(6.f, 6.f, 6.f), TankColor);
    AddShape(CylinderMesh, FVector(8.f, -30.f, 3.f), FVector(6.f, 6.f, 6.f), TankColor);

    // Machines with rotating tops: shared world state, visible to every session.
    AddMachine(FVector(-14.f, -12.f, 0.f), 90.f, MachineColor);
    AddMachine(FVector(-14.f, -6.f, 0.f), -120.f, MachineColorAlt);
    AddMachine(FVector(-14.f, 12.f, 0.f), 60.f, MachineColor);
    AddMachine(FVector(14.f, -12.f, 0.f), -75.f, MachineColorAlt);
    AddMachine(FVector(14.f, -6.f, 0.f), 110.f, MachineColor);
    AddMachine(FVector(14.f, 12.f, 0.f), -95.f, MachineColorAlt);

    // Two conveyor lines with sliding pallets.
    AddConveyor(FVector(-30.f, 0.f, 0.f), ConveyorColor);
    AddConveyor(FVector(30.f, 0.f, 0.f), ConveyorColor);
}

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

UStaticMeshComponent* AFactorySceneActor::AddShape(UStaticMesh* Mesh, const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color)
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
    Shape->RegisterComponent();
    Shape->SetWorldLocation(CenterMeters * MetersToCm);
    Shape->SetWorldScale3D(SizeMeters);
    return Shape;
}

void AFactorySceneActor::AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters, const FLinearColor& Color)
{
    AddShape(CubeMesh, CenterMeters, SizeMeters, Color);
    // Roof strip makes each hall readable from a distance.
    AddShape(CubeMesh, CenterMeters + FVector(0.f, 0.f, SizeMeters.Z * 0.5f + 0.3f), FVector(SizeMeters.X * 0.9f, SizeMeters.Y * 0.9f, 0.6f), HallColorAlt);
}

void AFactorySceneActor::AddMachine(const FVector& BaseMeters, float SpinDegPerSec, const FLinearColor& Color)
{
    AddShape(CubeMesh, BaseMeters + FVector(0.f, 0.f, 1.f), FVector(2.4f, 2.4f, 2.f), Color);
    UStaticMeshComponent* Top = AddShape(CubeMesh, BaseMeters + FVector(0.f, 0.f, 2.8f), FVector(1.4f, 1.4f, 1.4f), TankColor);
    SpinParts.Add(Top);
    SpinSpeeds.Add(SpinDegPerSec);
}

void AFactorySceneActor::AddConveyor(const FVector& BaseMeters, const FLinearColor& Color)
{
    AddShape(CubeMesh, BaseMeters + FVector(0.f, 0.f, 0.8f), FVector(14.f, 1.6f, 1.6f), Color);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        const FVector PalletMeters = BaseMeters + FVector(-5.f + Index * 5.f, 0.f, 1.9f);
        UStaticMeshComponent* Pallet = AddShape(CubeMesh, PalletMeters, FVector(1.6f, 1.6f, 0.6f), MachineColorAlt);
        SlideParts.Add(Pallet);
        SlideOrigins.Add(PalletMeters * MetersToCm);
        SlidePhases.Add(Index * 2.1f);
    }
}
