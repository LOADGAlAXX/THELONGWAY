#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UWorld;

// Coordinates are absolute centimetres, independent of streamed chunk origins.
namespace TLWBiomes
{
    FString NameAt(double X, double Y, double Z, int32 Seed);

    // R, G, B and A are linear grass, sand, wet soil and snow weights.
    FLinearColor GroundColor(double X, double Y, int32 Seed);

    void Populate(AActor& Owner, USceneComponent& ChunkRoot, double StartX, double EndX,
        double HalfWidth, TFunctionRef<double(double)> RoadY, TFunctionRef<double(double, double)> GroundZ, int32 Seed);

    void ClearApproach(UWorld& World);
}
