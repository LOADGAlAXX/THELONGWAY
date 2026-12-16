#include "TLWSkySubsystem.h"

#include "Components/SkyAtmosphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

void UTLWSkySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (!InWorld.IsGameWorld() || InWorld.GetNetMode() == NM_DedicatedServer ||
        !InWorld.GetMapName().EndsWith(TEXT("L_TLW_WorldGen_Prototype")))
    {
        return;
    }

    // The local camera manager has its final viewpoint after actor ticks.
    PostTick = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &UTLWSkySubsystem::FollowView);
}

void UTLWSkySubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldPostActorTick.Remove(PostTick);
    Atmosphere.Reset();
    Super::Deinitialize();
}

void UTLWSkySubsystem::FollowView(UWorld* World, ELevelTick, float)
{
    if (World != GetWorld() || !GEngine) return;
    const APlayerController* Player = GEngine->GetFirstLocalPlayerController(World);
    if (!Player) return;

    USkyAtmosphereComponent* Sky = Atmosphere.Get();
    if (!Sky)
    {
        for (TActorIterator<ASkyAtmosphere> It(World); It; ++It)
        {
            Sky = It->GetComponent();
            if (Sky && Sky->IsRegistered() && Sky->IsVisible())
            {
                Atmosphere = Sky;
                break;
            }
        }
        if (!Atmosphere.IsValid()) return;

        Sky->TransformMode = ESkyAtmosphereTransformMode::PlanetTopAtComponentTransform;
        Sky->SetMobility(EComponentMobility::Movable);
        Sky->MarkRenderStateDirty();
    }

    FVector View;
    FRotator Rotation;
    Player->GetPlayerViewPoint(View, Rotation);
    // Keep sea level below the lowest generated valleys, even after rebasing.
    // The flat world can travel thousands of km without climbing out of the sky.
    View.Z = -30000.0 - World->OriginLocation.Z;
#if WITH_STATE_STREAM_ACTOR
    // UE 5.9's state stream captures the transform on render-state creation.
    // Rebuild every 500 m at most while driving (under 2 cm of curvature).
    if (Sky->GetComponentLocation().Z != View.Z || FVector::DistSquared2D(Sky->GetComponentLocation(), View) >= FMath::Square(50000.0))
    {
        Sky->SetWorldLocation(View);
        Sky->MarkRenderStateDirty();
    }
#else
    Sky->SetWorldLocation(View);
#endif
}
