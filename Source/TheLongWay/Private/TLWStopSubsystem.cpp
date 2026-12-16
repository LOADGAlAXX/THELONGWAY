#include "TLWStopSubsystem.h"

#include "TLWRouteSubsystem.h"
#include "TLWHouse.h"
#include "TLWWorldSeed.h"
#include "Algo/BinarySearch.h"
#include "TLWWorldSupply.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr ETLWWorldSupplyType Stock[] = {
        ETLWWorldSupplyType::Fuel, ETLWWorldSupplyType::Water, ETLWWorldSupplyType::Food,
        ETLWWorldSupplyType::Medical, ETLWWorldSupplyType::Fuel
    };
    static_assert(UE_ARRAY_COUNT(Stock) <= 8, "Each stop uses an eight-bit collection mask");
}

ATLWStopStation::ATLWStopStation()
{
    bReplicates = true;
    SetNetCullDistanceSquared(FMath::Square(90000.0f));
    UStaticMeshComponent* Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Station"));
    RootComponent = Model;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Asset(TEXT("/Game/TLW/Models/SM_TLW_GasStation.SM_TLW_GasStation"));
    if (Asset.Succeeded()) Model->SetStaticMesh(Asset.Object);
    Model->SetCollisionProfileName(TEXT("BlockAll"));
}

ATLWStopHouse::ATLWStopHouse()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> House(TEXT("/Game/TLW/Models/SM_TLW_House_Interior_SingleStory.SM_TLW_House_Interior_SingleStory"));
    if (House.Succeeded()) CastChecked<UStaticMeshComponent>(GetRootComponent())->SetStaticMesh(House.Object);
}

void ATLWStopHouse::BeginPlay()
{
    Super::BeginPlay();
    TLWHouse::Prepare(*this);
}

UTLWStopSubsystem* UTLWStopSubsystem::Layout(const UWorld* World)
{
    UTLWStopSubsystem* Stops = World ? World->GetSubsystem<UTLWStopSubsystem>() : nullptr;
    if (!Stops) return nullptr;
    const int32 Seed = TLWWorldSeed::Get(World);
    if (!Seed) return nullptr;
    if (Seed == Stops->LayoutSeed) return Stops;

    // Each world keeps a private, ordered itinerary. Always reserve at least
    // 20 km for the last leg and leave no gap over 100 km, including the finish.
    Stops->LayoutSeed = Seed;
    Stops->Sites.Reset();
    Stops->Collected.Reset();
    FRandomStream Random(Seed ^ 0x4A7C12);
    const double Length = UTLWRouteSubsystem::DistanceKm(UTLWRouteSubsystem::EndX);
    double Km = 0.0;
    double X = 0.0;
    while (Length - Km > 100.0)
    {
        Km += Random.RandRange(20, FMath::Min(100, FMath::FloorToInt(Length - Km - 20.0)));
        // Invert the cumulative centreline distance instead of spacing stops by X.
        double High = UTLWRouteSubsystem::EndX;
        for (int32 Step = 0; Step < 36; ++Step)
        {
            const double Mid = (X + High) * 0.5;
            if (UTLWRouteSubsystem::DistanceKm(Mid) < Km) X = Mid;
            else High = Mid;
        }
        Stops->Sites.Add(FSite{X, UTLWRouteSubsystem::CenterY(X, Seed) + 1150.0, Random.FRand() < 0.5f});
    }
    return Stops;
}

int32 UTLWStopSubsystem::StopCount(const UWorld* World)
{
    const auto* Stops = Layout(World);
    return Stops ? Stops->Sites.Num() : 0;
}

double UTLWStopSubsystem::StopX(int32 Index, const UWorld* World)
{
    const auto* Stops = Layout(World);
    return Stops && Stops->Sites.IsValidIndex(Index - 1) ? Stops->Sites[Index - 1].X : -1.0;
}

bool UTLWStopSubsystem::IsGasStation(int32 Index, const UWorld* World)
{
    const auto* Stops = Layout(World);
    return Stops && Stops->Sites.IsValidIndex(Index - 1) && Stops->Sites[Index - 1].bStation;
}

int32 UTLWStopSubsystem::Nearest(double X) const
{
    const int32 Right = Algo::LowerBoundBy(Sites, X, &FSite::X);
    if (Right > 0 && (Right == Sites.Num() || X - Sites[Right-1].X < Sites[Right].X - X))
        return Right - 1;
    return Right;
}

bool UTLWStopSubsystem::IsClearing(double X, double Y, const UWorld* World)
{
    const auto* Stops = Layout(World);
    if (!Stops || Stops->Sites.IsEmpty()) return false;
    const FSite& Site = Stops->Sites[Stops->Nearest(X)];
    return FMath::Square(X - Site.X) + FMath::Square(Y - Site.Y) < FMath::Square(2500.0);
}

double UTLWStopSubsystem::NextStopKm(double X, const UWorld* World)
{
    const auto* Stops = Layout(World);
    if (!Stops) return -1.0;
    constexpr double ArrivalCm = 2500.0;
    const int32 Index = Algo::LowerBoundBy(Stops->Sites, X - ArrivalCm, &FSite::X);
    if (!Stops->Sites.IsValidIndex(Index)) return -1.0;
    const double Target = Stops->Sites[Index].X;
    if (Target - X <= ArrivalCm) return 0.0;
    return UTLWRouteSubsystem::DistanceKm(Target) - UTLWRouteSubsystem::DistanceKm(X);
}

TStatId UTLWStopSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTLWStopSubsystem, STATGROUP_Tickables);
}

void UTLWStopSubsystem::Tick(float DeltaTime)
{
    UWorld* World = GetWorld();
    if (!World->IsGameWorld()) return;
    TimeUntilRefresh -= DeltaTime;
    if (TimeUntilRefresh > 0.0f) return;
    TimeUntilRefresh = 0.2f;
    if (!StarterHouse.IsValid() && World->GetMapName().EndsWith(TEXT("L_TLW_WorldGen_Prototype")))
    {
        StarterHouse = TLWHouse::FindStarter(*World);
        if (StarterHouse.IsValid()) TLWHouse::Prepare(*StarterHouse.Get());
    }
    if (World->GetNetMode() == NM_Client) return;

    const UTLWRouteSubsystem* Route = World->GetSubsystem<UTLWRouteSubsystem>();
    if (!Route || !Layout(World) || Sites.IsEmpty()) return;

    // Multiple drivers sharing a stop also share its inventory. Wait for the road
    // and both ends of the pickup row to have collision before spawning physics.
    TSet<int32> Wanted;
    for (auto It = World->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* Controller = It->Get();
        const APawn* Driver = Controller ? Controller->GetPawn() : nullptr;
        if (!Driver) continue;
        const double X = Driver->GetActorLocation().X + World->OriginLocation.X;
        const int32 Index = Nearest(X);
        const double Target = Sites[Index].X;
        const double Range = Active.Contains(Index) ? 110000.0 : 90000.0;
        if (FMath::Abs(X - Target) < Range
            && Route->IsLoaded(Target - 250.0) && Route->IsLoaded(Target + 250.0))
        {
            Wanted.Add(Index);
        }
    }

    for (auto It = Active.CreateIterator(); It; ++It)
    {
        if (!Wanted.Contains(It.Key()))
        {
            UnloadStop(It.Key(), It.Value());
            It.RemoveCurrent();
        }
    }
    for (int32 Index : Wanted)
    {
        if (!Active.Contains(Index)) LoadStop(Index);
    }
}

void UTLWStopSubsystem::LoadStop(int32 Index)
{
    UWorld* World = GetWorld();
    const FSite& Site = Sites[Index];
    const double X = Site.X;
    const FVector Origin(World->OriginLocation);
    const double Y = Site.Y;
    const double Slope = (UTLWRouteSubsystem::CenterY(X + 100.0, LayoutSeed) - UTLWRouteSubsystem::CenterY(X - 100.0, LayoutSeed)) / 200.0;
    // The imported OBJ storefront faces local +Y. Turn it back toward traffic.
    const FRotator Rotation(0.0, 180.0 + FMath::RadiansToDegrees(FMath::Atan(Slope)), 0.0);
    const FVector Base(X, Y, UTLWRouteSubsystem::GroundZ(X, Y, LayoutSeed) - 6.0);
    ATLWStopStation* Station = World->SpawnActor<ATLWStopStation>(Site.bStation ? ATLWStopStation::StaticClass() : ATLWStopHouse::StaticClass(), Base - Origin, Rotation);
    if (!Station) return;

    FStop& Stop = Active.Add(Index);
    Stop.Station = Station;
    Stop.Supplies.SetNum(UE_ARRAY_COUNT(Stock));
    const uint8 Used = Collected.FindRef(Index);
    for (int32 Slot = 0; Slot < Stop.Supplies.Num(); ++Slot)
    {
        if (Used & (1u << Slot)) continue;
        const double PX = X + (Slot - 2) * 100.0;
        const double PY = UTLWRouteSubsystem::CenterY(PX, LayoutSeed) + 650.0;
        const FVector Point(PX, PY, UTLWRouteSubsystem::GroundZ(PX, PY, LayoutSeed) + 40.0);
        const FTransform Placement(Rotation, Point - Origin);
        ATLWWorldSupply* Item = World->SpawnActorDeferred<ATLWWorldSupply>(
            ATLWWorldSupply::StaticClass(), Placement, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Item) continue;
        Item->SupplyType = Stock[Slot];
        if (Stock[Slot] == ETLWWorldSupplyType::Food || Stock[Slot] == ETLWWorldSupplyType::Water) Item->Amount = 3.0f;
        Item->FinishSpawning(Placement);
        if (!Site.bStation)
        {
            Item->PlaceInHouse(Station->GetActorTransform(), Slot == 4);
        }
        Stop.Supplies[Slot] = Item;
    }
}

void UTLWStopSubsystem::UnloadStop(int32 Index, FStop& Stop)
{
    uint8& Used = Collected.FindOrAdd(Index);
    for (int32 Slot = 0; Slot < Stop.Supplies.Num(); ++Slot)
    {
        ATLWWorldSupply* Item = Stop.Supplies[Slot].Get();
        // Consumed supplies are already destroyed. Attached supplies now belong
        // to the vehicle and must travel with it beyond this terrain chunk.
        if (!Item || Item->GetAttachParentActor() || Item->GetOwner()) Used |= 1u << Slot;
        else Item->Destroy();
    }
    if (Stop.Station.IsValid())
    {
        TLWHouse::Release(*Stop.Station.Get());
        Stop.Station->Destroy();
    }
}
