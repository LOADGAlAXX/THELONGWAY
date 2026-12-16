#include "TLWRouteSubsystem.h"

#include "TLWBiomes.h"
#include "TLWWorldSeed.h"
#include "Algo/BinarySearch.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace TLWRoute
{
#include "TLWRouteSamples.inl"

constexpr double Join = 90620.63; // Last level cross-section before the old road dips underground
constexpr double East = 201600.0;
constexpr double StartX = 1401.3;
constexpr double Step = 800.0;
constexpr int32 Rows = 40;
constexpr double Length = Rows * Step;
constexpr double HalfWidth = 160000.0;
constexpr int32 Radius = 5;
constexpr int32 Last = 9238;
constexpr double Finish = UTLWRouteSubsystem::EndX;
static_assert(East + Last * Length <= Finish && East + (Last+1)*Length > Finish);

int32 IndexAt(double X)
{
    return FMath::FloorToInt((X - East) / Length);
}

double PathY(double X, int32 Seed = 0)
{
    if (X < 90720.0)
    {
        for (int32 I = 1; I < UE_ARRAY_COUNT(AuthoredPath); ++I)
        {
            const FVector2D& A = AuthoredPath[I-1];
            const FVector2D& B = AuthoredPath[I];
            if (X <= B.X)
            {
                return FMath::Lerp(A.Y, B.Y, (X - A.X) / (B.X - A.X));
            }
        }
    }
    const double ExitY = 4705.787 - (FMath::Min(X, East) - 90720.0) * 1.957 / 99.37;
    const double D = FMath::Max(0., X - East);
    const double Bend = (uint32(Seed)*2654435761u & 0x80000000u) ? -1. : 1.;
    return ExitY - 1900 * FMath::Sin(D/96000) + Bend * (7200 * (1-FMath::Cos(D/38000))
        - 1340 * (1-FMath::Cos(D/10030)) + 3900 * (1-FMath::Cos(D/83100)));
}

double SeamZ(double Y)
{
    const double V = FMath::Clamp(Y / Step + 252., 0., 504.);
    const int32 J = FMath::Min(503, FMath::FloorToInt(V));
    return FMath::Lerp(double(EastEdge[J]), double(EastEdge[J+1]), V-J) * (100./128.);
}

double ApproachZ(double X, double Y)
{
    const double U = FMath::Clamp((X-90400)/Step, 0., 139.);
    const double V = FMath::Clamp((Y-1600)/Step, 0., 5.);
    const int32 I = FMath::Min(138, FMath::FloorToInt(U));
    const int32 J = FMath::Min(4, FMath::FloorToInt(V));
    const auto Row = [V,J](int32 K)
    {
        return FMath::Lerp(double(Approach[K][J]), double(Approach[K][J+1]), V-J);
    };
    return FMath::Lerp(Row(I), Row(I+1), U-I) * (100./128.);
}

double Grade(double D)
{
    return -736.3 + 1500 * (1 - FMath::Cos(D/74000)) + 385 * (1 - FMath::Cos(D/16450))
        - 1700 * (1 - FMath::Cos(D/155200));
}

double Surface(double X, double Y, double Offset, int32 Seed)
{
    const double Dist = FMath::Abs(Offset);
    const double D = X-East;
    const double Crown = Dist <= 400 ? 4. : (Dist < 560 ? 4. - (Dist-400) * .05 : 0.);
    if (D < 0.)
    {
        const double Lift = FMath::Min(Crown, .25 + (X-Join)*.025);
        return ApproachZ(X,Y) + Lift;
    }
    // A wide, quiet verge keeps supplies and traffic off the steep slopes.
    const double Roughness = FMath::SmoothStep(1600., 65000., Dist);
    const double Phase = double(uint32(Seed)*2654435761u) * (6.283185307 / 4294967296.);
    const double Hills = Roughness * (6500*FMath::Sin(X/36000 + Y/21000 + Phase)
        + 3500*FMath::Cos(Y/12000-X/25000-Phase) + 1100*FMath::Sin(X/7100+Y/6300+3*Phase)
        + 9500*FMath::SmoothStep(60000., HalfWidth, Dist));
    const double Z = D >= 50000 ? Grade(D) + Hills :
        FMath::Lerp(SeamZ(Y), Grade(D) + Hills, FMath::SmoothStep(0.,50000.,D));
    return Z + Crown * FMath::Clamp((Finish-X)/1600.,0.,1.);
}

// Include the exact cross-section vertices in height queries, so the foliage
// roots land on the rendered triangles even far from the pavement.
const TArray<double>& Columns()
{
    static const TArray<double> Values = []
    {
        TArray<double> Result;
        for (int32 I=-50; I<=50; ++I)
        {
            if (I == 0)
            {
                Result.Append({-1600.,-800.,-560.,-400.,-376.,-366.,-29.,-19.,
                    19.,29.,366.,376.,400.,560.,800.,1600.});
            }
            else
            {
                Result.Add(I * 3200.);
            }
        }
        return Result;
    }();
    return Values;
}
}

double UTLWRouteSubsystem::CenterY(double X, int32 Seed)
{
    using namespace TLWRoute;
    if (X <= East) return PathY(X);
    const double A = East + Step * FMath::FloorToDouble((X-East)/Step);
    return FMath::Lerp(PathY(A,Seed), PathY(A+Step,Seed), (X-A)/Step);
}

double UTLWRouteSubsystem::GroundZ(double X, double Y, int32 Seed)
{
    using namespace TLWRoute;
    if (X < Join)
    {
        // Terrain west of the generated approach belongs to the authored level.
        return 0.;
    }
    if (X < East) return Surface(X, Y, Y-CenterY(X,Seed),Seed);
    const double A = East + Step * FMath::FloorToDouble((X-East)/Step);
    const double U = (X-A)/Step;
    const double YA = PathY(A,Seed);
    const double YB = PathY(A+Step,Seed);
    const double D = FMath::Clamp(Y-FMath::Lerp(YA,YB,U),-HalfWidth,HalfWidth);
    const auto& C = Columns();
    const int32 I = FMath::Clamp(Algo::LowerBound(C,D),1,C.Num()-1);
    const double L = C[I-1], R = C[I];
    const double V = (D-L)/(R-L);
    const double Z01 = Surface(A,YA+R,R,Seed);
    const double Z10 = Surface(A+Step,YB+L,L,Seed);
    return U+V <= 1 ? (1-U-V)*Surface(A,YA+L,L,Seed) + V*Z01 + U*Z10 :
        (U+V-1)*Surface(A+Step,YB+R,R,Seed) + (1-U)*Z01 + (1-V)*Z10;
}

double UTLWRouteSubsystem::DistanceKm(double X)
{
    using namespace TLWRoute;
    // Accumulate the real 3D polyline arc once. Retain one double per chunk,
    // with at most a few metres of interpolation error between checkpoints.
    static const TArray<double> Kilometres = []
    {
        TArray<double> Arc;
        double S = 0;
        FVector Previous(StartX, PathY(StartX), -5.46);
        auto Add = [&](const FVector& P) { S += FVector::Distance(P, Previous); Previous = P; };
        for (const auto& P : AuthoredPath)
        {
            if (P.X > StartX) Add(FVector(P.X, P.Y, 4. + (P.X-StartX)*.0142));
        }
        for (double X0=91200.; X0<=East; X0+=Step)
        {
            const double Y = PathY(X0);
            Add(FVector(X0,Y,ApproachZ(X0,Y)+4.));
        }
        Arc.Add(S);
        for (double X0=East+Step; X0<=Finish; X0+=Step)
        {
            Add(FVector(X0,PathY(X0),Grade(X0-East)+4.));
            if (int32(X0-East) % int32(Length) == 0 || X0==Finish) Arc.Add(S);
        }
        for (double& K : Arc) K *= 3000. / S;
        return Arc;
    }();
    if (X <= East) return Kilometres[0] * FMath::Clamp((X-StartX)/(East-StartX),0.,1.);
    if (X >= Finish) return 3000.;
    const int32 Index = IndexAt(X);
    const double A = East+Index*Length;
    return FMath::Lerp(Kilometres[Index],Kilometres[Index+1],(X-A)/FMath::Min(Length,Finish-A));
}

void UTLWRouteSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    bActive = InWorld.IsGameWorld() && InWorld.GetMapName().EndsWith(TEXT("L_TLW_WorldGen_Prototype"));
    if (bActive) TLWBiomes::ClearApproach(InWorld);
}

TStatId UTLWRouteSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTLWRouteSubsystem, STATGROUP_Tickables);
}

bool UTLWRouteSubsystem::IsLoaded(double X) const
{
    using namespace TLWRoute;
    return bActive && (X < Join || Chunks.FindRef(X < East ? -1 : IndexAt(X)).IsValid());
}

void UTLWRouteSubsystem::Tick(float DeltaTime)
{
    using namespace TLWRoute;
    if (!bActive) return;
    const int32 Seed = TLWWorldSeed::Get(GetWorld());
    if (!Seed) return;
    if (ActiveSeed != Seed)
    {
        for (auto& Pair : Chunks) if (AActor* A = Pair.Value.Get()) A->Destroy();
        Chunks.Reset();
        ActiveSeed = Seed;
    }
    TSet<int32> Wanted;
    int32 Next = INDEX_NONE;
    int32 Closest = MAX_int32;
    bool bNearApproach = false;
    for (auto It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC = It->Get();
        const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
        if (!Pawn) continue;
        const double X = Pawn->GetActorLocation().X + GetWorld()->OriginLocation.X;
        bNearApproach |= X>=-400000 && X<=East+200000;
        const int32 Current = X>=Join && X<East ? -1 : IndexAt(X);
        for (int32 I=FMath::Max(-1,Current-Radius-1); I<=FMath::Min(Last+1,Current+Radius+1); ++I)
        {
            Wanted.Add(I);
            const int32 Range = FMath::Abs(I-Current);
            if (Range<=Radius && Range<Closest && !Chunks.FindRef(I).IsValid())
            {
                Closest = Range;
                Next = I;
            }
        }
    }
    if (bNearApproach && GetWorld()->TimeSeconds >= NextClear)
    {
        TLWBiomes::ClearApproach(*GetWorld());
        NextClear = GetWorld()->TimeSeconds + 1.;
    }
    for (auto It=Chunks.CreateIterator(); It; ++It)
    {
        if (!Wanted.Contains(It.Key()))
        {
            if (AActor* A = It.Value().Get()) A->Destroy();
            It.RemoveCurrent();
        }
    }
    // Stagger collision cooks. A teleport always builds the occupied tile first.
    if (Closest < MAX_int32) BuildChunk(Next);
}

void UTLWRouteSubsystem::BuildChunk(int32 Index)
{
    using namespace TLWRoute;
    const int32 Seed = ActiveSeed;
    const double Start = Index < 0 ? Join : East + Index*Length;
    const double End = Index < 0 ? East : Start + Length;
    const FVector Origin(Start,CenterY(Start,Seed),0.);
    const FVector LocalOrigin = Origin - FVector(GetWorld()->OriginLocation);
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    AActor* Owner = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), LocalOrigin, FRotator::ZeroRotator, Params);
    if (!Owner) return;
    UTLWRouteMesh* Mesh = NewObject<UTLWRouteMesh>(Owner);
    Owner->SetRootComponent(Mesh);
    Mesh->SetWorldLocation(LocalOrigin);
    Mesh->SetMobility(EComponentMobility::Static);
    Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->bUseAsyncCooking = false;
    Mesh->bUseComplexAsSimpleCollision = true;
    enum { Asphalt, Gravel, Yellow, White, Terrain, Count };
    FProcMeshSection Parts[Count];
    const auto& C = Columns();
    const int32 RowCount = Index < 0 ? 139 : Rows;
    TArray<FProcMeshVertex> Previous, Current;
    Previous.SetNum(C.Num());
    Current.SetNum(C.Num());
    for (int32 I=0; I<=RowCount; ++I)
    {
        const double X = I==0 ? Start : End-(RowCount-I)*Step;
        const double Y = CenterY(X,Seed);
        for (int32 J=0; J<C.Num(); ++J)
        {
            if (Index<0 && FMath::Abs(C[J])>560) continue;
            const double P = Y+C[J];
            const double Z = Surface(X,P,C[J],Seed);
            FProcMeshVertex& V = Current[J];
            V.Position = FVector(X,P,Z)-Origin;
            V.Color = TLWBiomes::GroundColor(X,P,Seed).ToFColor(false);
            V.UV0 = FVector2D((X-East)/Step,C[J]/800.+.5);
        }
        if (I>0)
        {
            for (int32 J=0; J<C.Num()-1; ++J)
            {
                const double D = FMath::Abs((C[J]+C[J+1])*.5);
                if (Index<0 && D>560) continue;
                const int32 Material = D>560 || X>Finish ? Terrain : D>400 ? Gravel :
                    D==24 ? Yellow : D==371 && I%2 ? White : Asphalt;
                FProcMeshSection& Part = Parts[Material];
                const uint32 K = Part.ProcVertexBuffer.Num();
                const FVector Normal = FVector::CrossProduct(Current[J].Position-Previous[J].Position,
                    Previous[J+1].Position-Previous[J].Position).GetSafeNormal();
                for (auto* Source : {&Previous[J], &Previous[J+1], &Current[J], &Current[J+1]})
                {
                    FProcMeshVertex& V = Part.ProcVertexBuffer.Add_GetRef(*Source);
                    V.Normal = Normal;
                    if (Material == Terrain)
                    {
                        V.UV0 = FVector2D(V.Position.X/800.,(V.Position.Y+Origin.Y)/800.);
                    }
                    Part.SectionLocalBox += V.Position;
                }
                Part.ProcIndexBuffer.Append({K,K+1,K+2,K+2,K+1,K+3});
            }
        }
        Swap(Current,Previous);
    }
    const TCHAR* Paths[] = { TEXT("/Game/TLW/Materials/M_TLW_Road.M_TLW_Road"), TEXT("/Game/TLW/Road/Gravel.Gravel"),
        TEXT("/Game/TLW/Road/Stripe.Stripe"), TEXT("/Game/TLW/Road/Edge.Edge"), TEXT("/Game/TLW/Materials/M_TLW_RouteGround.M_TLW_RouteGround") };
    for (int32 I=0; I<Count; ++I)
    {
        if (Parts[I].ProcIndexBuffer.IsEmpty()) continue;
        Parts[I].bEnableCollision = true;
        Mesh->CollisionKey = FString::Printf(TEXT("TLW_v2_%d_%d_%d"), Seed, Index, I);
        Mesh->SetProcMeshSection(I,Parts[I]);
        Mesh->SetMaterial(I,LoadObject<UMaterialInterface>(nullptr,Paths[I]));
    }
    Mesh->RegisterComponent();
    if (Index>=0)
    {
        TLWBiomes::Populate(*Owner,*Mesh,Start,End,HalfWidth,
            [Seed](double X){return CenterY(X,Seed);},
            [Seed](double X,double Y){return GroundZ(X,Y,Seed);},Seed);
    }
    Chunks.Add(Index,Owner);
}
