#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ProceduralMeshComponent.h"
#include "TLWRouteSubsystem.generated.h"

/** Loads the highway around each player in game worlds. Coordinates are absolute UE centimetres. */
UCLASS()
class THELONGWAY_API UTLWRouteSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static constexpr double EndX = 295822400.0;
    static double CenterY(double X, int32 Seed = 0);
    static double GroundZ(double X, double Y, int32 Seed = 0);
    static double DistanceKm(double X);
    bool IsLoaded(double X) const;

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    void BuildChunk(int32 Index);
    int32 ActiveSeed = 0;
    bool bActive = false;
    double NextClear = 0.;
    TMap<int32, TWeakObjectPtr<AActor>> Chunks;
};

// UE 5.9 keys triangle collision by the provider's mesh ID. Without this,
// sections from different chunks can reuse the first chunk's physics data.
UCLASS()
class UTLWRouteMesh : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    FString CollisionKey;
    virtual void GetMeshId(FString& OutMeshId) override { OutMeshId = CollisionKey; }
};
