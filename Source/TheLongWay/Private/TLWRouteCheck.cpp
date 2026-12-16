// Standalone developer smoke test. Run with -game -TLWRouteCheck -UseFixedTimeStep -fps=60.
#if WITH_DEV_AUTOMATION_TESTS
#include "TLWRouteSubsystem.h"
#include "TLWBiomes.h"
#include "TLWWorldSupply.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "TLWStopSubsystem.h"
#include "TLWWorldSeed.h"
#include "SurvivalHUDWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "LongWayVehiclePawn.h"

namespace
{
void CheckLongWay(UWorld* World, ELevelTick, float)
{
    if (!World || World->WorldType != EWorldType::Game || World->GetNetMode()!=NM_Standalone) return;
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("TLWRouteCheck"));
    if (!Enabled) return;
    auto* PC = World->GetFirstPlayerController();
    APawn* Driver = PC ? PC->GetPawn() : nullptr;
    if (!Driver) return;
    static int32 Frame = 0;
    ++Frame;
    if (FParse::Param(FCommandLine::Get(), TEXT("TLWHandlingCheck")))
    {
        auto Key = [PC](FKey K, bool Down)
        {
            PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), K,
                Down ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
        };
        auto* Car = CastChecked<ALongWayVehiclePawn>(Driver);
        if (Frame==60) Key(EKeys::D,true);
        if (Frame==300 || Frame==310)
            UE_LOG(LogTemp,Display,TEXT("Consume %d food %.6f water %.6f"),Frame,Car->GetFoodPercent(),Car->GetWaterPercent());
        if (Frame==300 || Frame==305)
        {
            Key(EKeys::One,Frame==300);
            Key(EKeys::Two,Frame==300);
        }
        if (Frame==120) Key(EKeys::W,true);
        if (Frame==190) Key(EKeys::W,false);
        if (Frame==360) Key(EKeys::D,false);
        if (Frame%30==0)
            UE_LOG(LogTemp, Display, TEXT("Handling %d speed %.2f yaw %.2f pos %s"),Frame,
                Driver->GetVelocity().Size()*.036,Driver->GetActorRotation().Yaw,*Driver->GetActorLocation().ToString());
        if (Frame==420) FPlatformMisc::RequestExit(false);
        return;
    }
    static const bool Sky = FParse::Param(FCommandLine::Get(), TEXT("TLWSkyCheck"));
    if (Sky && Frame % 60 == 54)
    {
        const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots/SkyCheck"),
            FString::Printf(TEXT("Sky_%02d.png"), Frame/60));
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File), false, false);
    }
    if (Frame % 60) return;
    if (auto* Vehicle = Cast<ALongWayVehiclePawn>(Driver))
    {
        UE_LOG(LogTemp,Display,TEXT("SurvivalCheck %d food %.5f water %.5f hp %.5f"),Frame,
            Vehicle->GetFoodPercent(),Vehicle->GetWaterPercent(),Vehicle->GetHealthPercent());
    }
    using R = UTLWRouteSubsystem;
    using S = UTLWStopSubsystem;
    const int32 Seed = TLWWorldSeed::Get(World);
    const int32 Count = S::StopCount(World);
    double Last = 0, Min = 3000, Max = 0;
    for (int32 I=1; I<=Count; ++I)
    {
        const double Km = R::DistanceKm(S::StopX(I,World));
        Min = FMath::Min(Min, Km-Last);
        Max = FMath::Max(Max, Km-Last);
        Last = Km;
    }
    TArray<UUserWidget*> UI;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World,UI,USurvivalHUDWidget::StaticClass(),true);
    UTextBlock* Label = UI.Num()==1 ? Cast<UTextBlock>(UI[0]->GetWidgetFromName(TEXT("Route"))) : nullptr;
    const FVector P = Driver->GetActorLocation();
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(RouteCheck),false,Driver);
    const bool Ground = World->LineTraceSingleByChannel(Hit,P,P-FVector(0,0,350),ECC_Visibility,Params);
    FHitResult Deck;
    World->LineTraceSingleByChannel(Deck,P+FVector(0,0,5000),P-FVector(0,0,5000),ECC_Visibility,Params);
    UE_LOG(LogTemp, Display, TEXT("Deck %s expected %.1f loaded %d actor %s"),*Deck.Location.ToString(),R::GroundZ(P.X,P.Y,Seed), World->GetSubsystem<R>()->IsLoaded(P.X),*GetNameSafe(Deck.GetActor()));
    UE_LOG(LogTemp,Display,TEXT("Elevation above deck %.2f"),P.Z-R::GroundZ(P.X,P.Y,Seed));
    int32 Stations = 0;
    for(TActorIterator<ATLWStopStation> It(World); It; ++It) ++Stations;
    UE_LOG(LogTemp,Display,TEXT("RouteCheck frame %d seed %d stops %d gaps %.3f..%.3f station %d ground %d pos %s HUD %s"),
        Frame,Seed,Count,Min,Max,Stations,Ground,*P.ToString(),Label ? *Label->GetText().ToString() : TEXT("missing"));
    TArray<double> Targets = {150000., 280000., Count ? S::StopX(1,World) : 0., R::EndX/2, R::EndX-2000.};
    if (FParse::Param(FCommandLine::Get(), TEXT("TLWFullCheck")))
    {
        Targets.Reset();
        for (int32 I=1; I<=Count; ++I) Targets.Add(S::StopX(I,World));
        for (double Sample=300000.; Sample<R::EndX; Sample+=2000000.) Targets.Add(Sample);
        Targets.Add(R::EndX-2000.);
        int32 Items=0, Houses=0, Instances=0, Misses=0;
        for (TActorIterator<ATLWStopHouse> House(World); House; ++House)
        {
            int32 Inside=0;
            for (TActorIterator<ATLWWorldSupply> Item(World); Item; ++Item)
            {
                const FVector Local=House->GetActorTransform().InverseTransformPosition(Item->GetActorLocation());
                if (FMath::Abs(Local.X)<200 && FMath::Abs(Local.Y)<160 && Local.Z>=18 && Local.Z<260) ++Inside;
            }
            UE_LOG(LogTemp,Display,TEXT("HouseCheck inside %d"),Inside);
        }
        for (TActorIterator<ATLWWorldSupply> It(World); It; ++It)
            if (FVector::Dist(P,It->GetActorLocation())<2000.) ++Items;
        for (TActorIterator<ATLWStopHouse> It(World); It; ++It) ++Houses;
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            if (!Cast<UTLWRouteMesh>(It->GetRootComponent())) continue;
            TInlineComponentArray<UInstancedStaticMeshComponent*> Components(*It);
            for (auto* C : Components) Instances+=C->GetInstanceCount();
        }
        if (P.X>201600.)
        {
            for (double DX : {-200.,0.,200.})
            for (double DY : {-380.,0.,380.,-550.,550.})
            {
                const double XX=P.X+DX, YY=R::CenterY(XX,Seed)+DY;
                const FVector Q(XX,YY,R::GroundZ(XX,YY,Seed));
                FHitResult Test;
                if (!World->LineTraceSingleByChannel(Test,Q+FVector(0,0,50),Q-FVector(0,0,50),ECC_Visibility,Params)
                    || FMath::Abs(Test.Location.Z-Q.Z)>4.) ++Misses;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Survey %d items %d houses %d instances %d misses %d biome %s"),Frame/60-1,Items,Houses,Instances,Misses,*TLWBiomes::NameAt(P.X,P.Y,P.Z-130,Seed));
    }
    if (Sky)
    {
        Targets.Reset();
        for (int32 Km=100; Km<3000; Km+=100)
        {
            double Low=0., High=R::EndX;
            for (int32 Step=0; Step<32; ++Step)
            {
                const double Mid=(Low+High)*.5;
                if (R::DistanceKm(Mid)<Km) Low=Mid;
                else High=Mid;
            }
            Targets.Add(High);
        }
        Targets.Add(R::EndX-2000.);
    }
    const int32 Index = Frame/60-1;
    if(Index >= Targets.Num()) { FPlatformMisc::RequestExit(false); return; }
    const double X=Targets[Index], Y=R::CenterY(X,Seed);
    Driver->SetActorLocation(FVector(X,Y,R::GroundZ(X,Y,Seed)+150),false,nullptr,ETeleportType::ResetPhysics);
}
const FDelegateHandle CheckHandle = FWorldDelegates::OnWorldPostActorTick.AddStatic(&CheckLongWay);
}
#endif
