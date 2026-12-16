#include "FactoryGameMode.h"
#include "FactoryScene.h"
#include "FactoryStreamCoordinator.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AFactoryGameMode::AFactoryGameMode()
{
    // Views are produced by per-session scene captures, not by the local player's pawn.
}

static FString GetFactoryArg(const TCHAR* Key, const FString& DefaultValue)
{
    FString Value;
    if (FParse::Value(FCommandLine::Get(), Key, Value))
    {
        return Value;
    }
    return DefaultValue;
}

static void ApplyQuality(UWorld* World)
{
    const FString Quality = GetFactoryArg(TEXT("FactoryQuality="), TEXT("Medium"));
    const int32 Fps = FMath::Clamp(FCString::Atoi(*GetFactoryArg(TEXT("FactoryFps="), TEXT("30"))), 1, 120);

    if (GEngine)
    {
        GEngine->Exec(World, *FString::Printf(TEXT("t.MaxFPS %d"), Fps));
        if (Quality.Equals(TEXT("Low"), ESearchCase::IgnoreCase))
        {
            GEngine->Exec(World, TEXT("r.ShadowQuality 0"));
            GEngine->Exec(World, TEXT("r.ScreenPercentage 60"));
            GEngine->Exec(World, TEXT("r.BloomQuality 0"));
            GEngine->Exec(World, TEXT("r.AmbientOcclusionLevels 0"));
        }
        else
        {
            GEngine->Exec(World, TEXT("r.ScreenPercentage 100"));
        }
    }
}

void AFactoryGameMode::StartPlay()
{
    Super::StartPlay();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    ApplyQuality(World);

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    World->SpawnActor<AFactorySceneActor>(AFactorySceneActor::StaticClass(), FTransform::Identity, Params);
    World->SpawnActor<AFactoryStreamCoordinator>(AFactoryStreamCoordinator::StaticClass(), FTransform::Identity, Params);

    // Key light (casts shadows) and fill light (no shadows), both movable to avoid baked lighting.
    const FTransform KeyTransform(FRotator(-50.f, 30.f, 0.f));
    if (ADirectionalLight* KeyLight = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), KeyTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        KeyLight->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        KeyLight->GetLightComponent()->SetIntensity(4.f);
        KeyLight->GetLightComponent()->SetCastShadows(true);
        KeyLight->FinishSpawning(KeyTransform);
    }

    const FTransform FillTransform(FRotator(-30.f, 210.f, 0.f));
    if (ADirectionalLight* FillLight = World->SpawnActorDeferred<ADirectionalLight>(ADirectionalLight::StaticClass(), FillTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
    {
        FillLight->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        FillLight->GetLightComponent()->SetIntensity(1.5f);
        FillLight->GetLightComponent()->SetCastShadows(false);
        FillLight->FinishSpawning(FillTransform);
    }
}
