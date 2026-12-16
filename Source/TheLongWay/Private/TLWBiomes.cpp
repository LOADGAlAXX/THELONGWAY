#include "TLWBiomes.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InstancedFoliageActor.h"
#include "TLWRouteSubsystem.h"
#include "TLWStopSubsystem.h"
#include "TLWWorldSeed.h"

namespace
{
    constexpr double LandscapeEnd = 201600.0;
    constexpr double RoadClearance = 1250.0;
    constexpr double Cell = 1540.0;

    // Cumulative distribution of oak, pine and boulder. The remainder is rock.
    struct FZone
    {
        const TCHAR* Name;
        FLinearColor Cover;
        float Density;
        float Oak;
        float Pine;
        float Boulder;
    };

    const FZone Zones[] = {
        {TEXT("Meadow"),        {.95f,.05f,0.f,0.f}, .14f, .37f,.43f,.50f},
        {TEXT("Oak woodland"),  {.78f,.02f,.20f,0.f}, .68f, .76f,.86f,.91f},
        {TEXT("Pine forest"),   {.58f,.05f,.37f,0.f}, .86f, .05f,.86f,.93f},
        {TEXT("Rocky upland"),  {.15f,.72f,.13f,0.f}, .46f, .02f,.23f,.55f},
        {TEXT("Wetland"),       {.09f,.02f,.89f,0.f}, .29f, .60f,.63f,.73f},
        {TEXT("Sand flats"),    {.01f,.99f,0.f,0.f}, .12f, .01f,.01f,.25f},
        {TEXT("Snowfield"),     {0.f,.02f,.02f,.96f}, .27f, 0.f,.54f,.82f}
    };

    // Stable across restarts, load order and engine versions.
    uint32 Mix(uint32 Value)
    {
        Value = (Value ^ (Value >> 16)) * 0x7feb352du;
        Value = (Value ^ (Value >> 15)) * 0x846ca68bu;
        return Value ^ (Value >> 16);
    }

    // Keep tree variation independent of instance order and World Partition
    // cell reloads. Pitch is reserved for rare downed pines, well off the road.
    FRotator TreeRotation(double X, double Y, uint32 Seed, bool bCanFall)
    {
        const uint32 Key = Mix(Mix(static_cast<uint32>(FMath::RoundToInt(X)) ^ Seed)
            ^ static_cast<uint32>(FMath::RoundToInt(Y)));
        const double Yaw = (Key & 0xffffu) * (360.0 / 65536.0);
        const bool bFallen = bCanFall && Mix(Key) % 1000u == 0;
        return FRotator(bFallen ? 82.0 : 0.0, Yaw, 0.0);
    }

    const FZone& Region(int32 Index, int32 WorldSeed)
    {
        if (Index <= 0)
        {
            return Zones[0];
        }
        // Alternating sets prevent adjacent regions selecting the same biome.
        const uint32 Seed = Mix(static_cast<uint32>(WorldSeed) + Index);
        return Zones[Index % 2 ? 1 + 2 * (Seed % 3) : 2 * (Seed % 4)];
    }

    struct FBlend
    {
        const FZone& A;
        const FZone& B;
        float Weight;
    };

    FBlend Climate(double X, double Y, int32 Seed)
    {
        // A region spans about 12 km. Warp its boundary in world space so it
        // does not form a straight line or coincide with chunk boundaries.
        const double Bend = 90000.0 * FMath::Sin(Y / 78000.0 + X / 183000.0)
            + 16000.0 * FMath::Sin(Y / 17000.0 - X / 65000.0);
        const double Phase = (X - LandscapeEnd + Bend) / 1200000.0 + .5;
        const int32 Index = FMath::FloorToInt(Phase);
        const float Weight = static_cast<float>(FMath::SmoothStep(.92, 1.0, Phase - Index));
        return {Region(Index, Seed), Region(Index + 1, Seed), Weight};
    }

    struct FSpecies
    {
        const TCHAR* MeshPath;
        int32 CullDistance;
    };

    const FSpecies Species[] = {
        {TEXT("/Game/TLW/Wild/SM_TLW_Oak.SM_TLW_Oak"), 85000},
        {TEXT("/Game/TLW/Wild/SM_TLW_Pine.SM_TLW_Pine"), 95000},
        {TEXT("/Game/TLW/Wild/SM_TLW_Boulder.SM_TLW_Boulder"), 48000},
        {TEXT("/Game/TLW/Wild/SM_TLW_Rock.SM_TLW_Rock"), 16000}
    };
}

FString TLWBiomes::NameAt(double X, double Y, double Z, int32 Seed)
{
    if (X <= LandscapeEnd)
    {
        // Same thresholds as SourceArt/Wild/place_biomes.py on the starter landscape.
        const double Exposure = Z + 340 * FMath::Sin(Y / 17400) + 170 * FMath::Cos(X / 9800);
        return Zones[Exposure > 1000 ? 3 : Exposure > 280 ? 2 : Exposure > -430 ? 0 : 1].Name;
    }
    const FBlend Blend = Climate(X, Y, Seed);
    return Blend.Weight < .5f ? Blend.A.Name : Blend.B.Name;
}

FLinearColor TLWBiomes::GroundColor(double X, double Y, int32 Seed)
{
    const FBlend Blend = Climate(X, Y, Seed);
    return FMath::Lerp(Blend.A.Cover, Blend.B.Cover, Blend.Weight);
}

void TLWBiomes::Populate(AActor& Owner, USceneComponent& ChunkRoot, double StartX, double EndX,
    double HalfWidth, TFunctionRef<double(double)> RoadY, TFunctionRef<double(double, double)> GroundZ, int32 Seed)
{
    if (EndX <= LandscapeEnd || Owner.GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const FVector Origin(Owner.GetWorld()->OriginLocation);
    TArray<FTransform> Transforms[UE_ARRAY_COUNT(Species)];
    // Each cell chooses a unique jittered point, then the half-open chunk
    // interval decides its owner. No duplicates even when chunks split cells.
    StartX = FMath::Max(StartX, LandscapeEnd);
    for (int32 I = FMath::FloorToInt(StartX / Cell); I * Cell < EndX; ++I)
    {
        const double Center = RoadY((I + .5) * Cell);
        const int32 MinJ = FMath::FloorToInt((Center - HalfWidth) / Cell) - 1;
        const int32 MaxJ = FMath::CeilToInt((Center + HalfWidth) / Cell) + 1;
        for (int32 J = MinJ; J < MaxJ; ++J)
        {
            FRandomStream Random(static_cast<int32>(Mix(Mix(I + static_cast<uint32>(Seed)) ^ static_cast<uint32>(J))));
            const double X = (I + .14 + .72 * Random.FRand()) * Cell;
            if (X < StartX || X >= EndX)
            {
                continue;
            }

            const double Y = (J + .14 + .72 * Random.FRand()) * Cell;
            const double Offset = FMath::Abs(Y - RoadY(X));
            if (Offset < RoadClearance || Offset > HalfWidth - 500)
            {
                continue;
            }

            if (UTLWStopSubsystem::IsClearing(X, Y, Owner.GetWorld()))
            {
                continue;
            }

            const FBlend Blend = Climate(X, Y, Seed);
            const FZone& Zone = Random.FRand() < Blend.Weight ? Blend.B : Blend.A;
            const float Patch = static_cast<float>(FMath::Cos(X / 3100 + Y / 5100) * FMath::Sin(Y / 3700));
            if (Random.FRand() > Zone.Density * (1.f + .65f * Patch))
            {
                continue;
            }

            const float Roll = Random.FRand();
            const int32 Kind = Roll < Zone.Oak ? 0 : Roll < Zone.Pine ? 1 : Roll < Zone.Boulder ? 2 : 3;
            const double Scale = Kind < 2 ? Random.FRandRange(.64f, 1.34f) : Random.FRandRange(.48f, 1.75f);
            const FVector Size(Scale, Scale, Scale * Random.FRandRange(.78f, 1.25f));
            const FRotator Rotation = Kind < 2
                ? TreeRotation(X, Y, Seed, Kind == 1 && Offset > 4000 && Offset < HalfWidth - 3000)
                : FRotator(0, Random.FRandRange(-180.f, 180.f), 0);
            const FVector Location(X, Y, GroundZ(X, Y) - 3);
            Transforms[Kind].Emplace(Rotation, Location - Origin, Size);
        }
    }

    for (int32 Kind = 0; Kind < static_cast<int32>(UE_ARRAY_COUNT(Species)); ++Kind)
    {
        if (Transforms[Kind].IsEmpty())
        {
            continue;
        }
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Species[Kind].MeshPath);
        if (!Mesh)
        {
            continue;
        }
        auto* Instances = NewObject<UInstancedStaticMeshComponent>(&Owner);
        Instances->SetupAttachment(&ChunkRoot);
        Instances->SetStaticMesh(Mesh);
        Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Instances->SetCanEverAffectNavigation(false);
        Instances->SetCullDistances(0, Species[Kind].CullDistance);
        Instances->RegisterComponent();
        Instances->AddInstances(Transforms[Kind], false, true, false);
    }
}

void TLWBiomes::ClearApproach(UWorld& World)
{
    // Fix only in-game copies. A late-loaded World Partition component gets
    // its own pass, while previously processed components cost one tag check.
    static const FName Prepared(TEXT("TLW.StarterFoliagePrepared"));
    static const FName Oak(TEXT("SM_TLW_Oak"));
    static const FName Pine(TEXT("SM_TLW_Pine"));
    const FVector Origin(World.OriginLocation);
    const int32 Seed = TLWWorldSeed::Get(&World);
    constexpr double Start = 90720.0;
    const FBox Corridor(FVector(Start - 500, 0, -50000) - Origin,
        FVector(LandscapeEnd + 500, 6500, 50000) - Origin);
    for (TActorIterator<AInstancedFoliageActor> It(&World); It; ++It)
    {
        TInlineComponentArray<UInstancedStaticMeshComponent*> Components(*It);
        for (UInstancedStaticMeshComponent* Component : Components)
        {
            if (Component->ComponentHasTag(Prepared) || !Component->IsRegistered() ||
                !Component->GetStaticMesh() || Component->GetInstanceCount() == 0)
            {
                continue;
            }
            const FName MeshName = Component->GetStaticMesh()->GetFName();
            const bool bTree = MeshName == Oak || MeshName == Pine;
            const bool bTrim = Component->Bounds.GetBox().Intersect(Corridor);
            if (!bTree && !bTrim)
            {
                Component->ComponentTags.Add(Prepared);
                continue;
            }
            bool bComplete = true;
            bool bUpdated = false;
            TArray<int32> Remove;
            for (int32 Index = Component->GetInstanceCount() - 1; Index >= 0; --Index)
            {
                FTransform Transform;
                if (Component->GetInstanceTransform(Index, Transform, true))
                {
                    const FVector P = Transform.GetLocation() + Origin;
                    if (bTrim && P.X >= Start - 500 && P.X <= LandscapeEnd &&
                        FMath::Abs(P.Y - UTLWRouteSubsystem::CenterY(P.X, Seed)) < RoadClearance)
                    {
                        Remove.Add(Index);
                    }
                    else if (bTree)
                    {
                        // Old Python rotation tuples randomized roll instead of yaw.
                        // Match the fixed authored scatter script's seed and protect
                        // the road, house and supplies within the central strip.
                        const FQuat Rotation = TreeRotation(P.X, P.Y, 13743u,
                            MeshName == Pine && FMath::Abs(P.Y) > 10000).Quaternion();
                        if (!Transform.GetRotation().Equals(Rotation, 1.e-5))
                        {
                            Transform.SetRotation(Rotation);
                            bComplete &= Component->UpdateInstanceTransform(Index, Transform, true, false, true);
                            bUpdated = true;
                        }
                    }
                }
                else
                {
                    bComplete = false;
                }
            }
            if (bUpdated)
            {
                Component->MarkRenderStateDirty();
            }
            if (!Remove.IsEmpty())
            {
                bComplete &= Component->RemoveInstances(Remove, true);
            }
            if (bComplete)
            {
                Component->ComponentTags.Add(Prepared);
            }
        }
    }
}
