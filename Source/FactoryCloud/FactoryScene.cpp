#include "FactoryScene.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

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

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (MatFinder.Succeeded())
    {
        BasicMaterial = MatFinder.Object;
    }
}

void AFactorySceneActor::BeginPlay()
{
    Super::BeginPlay();

    // Ground: 120m x 80m
    AddBox(FVector(0.f, 0.f, -0.1f), FVector(120.f, 80.f, 0.2f));

    // Factory halls
    AddBuilding(FVector(-25.f, 0.f, 4.f), FVector(24.f, 14.f, 8.f));
    AddBuilding(FVector(20.f, 12.f, 3.f), FVector(18.f, 10.f, 6.f));
    AddBuilding(FVector(15.f, -18.f, 2.5f), FVector(12.f, 8.f, 5.f));

    // Machines with rotating tops (animation proves live rendering)
    AddMachine(FVector(-5.f, -8.f, 0.f), 90.f);
    AddMachine(FVector(-5.f, 0.f, 0.f), -120.f);
    AddMachine(FVector(-5.f, 8.f, 0.f), 60.f);
}

void AFactorySceneActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    for (int32 i = 0; i < SpinParts.Num(); ++i)
    {
        if (UStaticMeshComponent* Part = SpinParts[i])
        {
            Part->AddLocalRotation(FRotator(0.f, SpinSpeeds[i] * DeltaSeconds, 0.f));
        }
    }
}

UStaticMeshComponent* AFactorySceneActor::AddBox(const FVector& CenterMeters, const FVector& SizeMeters)
{
    UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this);
    Box->SetMobility(EComponentMobility::Movable);
    Box->SetupAttachment(SceneRoot);
    if (CubeMesh)
    {
        Box->SetStaticMesh(CubeMesh);
    }
    if (BasicMaterial)
    {
        Box->SetMaterial(0, BasicMaterial);
    }
    Box->RegisterComponent();
    Box->SetWorldLocation(CenterMeters * 100.f);
    Box->SetWorldScale3D(SizeMeters);
    return Box;
}

void AFactorySceneActor::AddBuilding(const FVector& CenterMeters, const FVector& SizeMeters)
{
    AddBox(CenterMeters, SizeMeters);
}

void AFactorySceneActor::AddMachine(const FVector& BaseMeters, float SpinDegPerSec)
{
    AddBox(BaseMeters + FVector(0.f, 0.f, 1.f), FVector(2.f, 2.f, 2.f));
    UStaticMeshComponent* Top = AddBox(BaseMeters + FVector(0.f, 0.f, 2.6f), FVector(1.2f, 1.2f, 1.2f));
    SpinParts.Add(Top);
    SpinSpeeds.Add(SpinDegPerSec);
}
