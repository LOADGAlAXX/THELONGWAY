#if WITH_DEV_AUTOMATION_TESTS
#include "TLWExplorer.h"
#include "TLWHouse.h"
#include "LongWayVehiclePawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
void WalkCheck(UWorld* W,ELevelTick,float)
{
    if (!W || !W->IsGameWorld() || !FParse::Param(FCommandLine::Get(),TEXT("TLWWalkCheck"))) return;
    auto* PC=W->GetFirstPlayerController();
    APawn* P=PC ? PC->GetPawn() : nullptr;
    if (!P) return;
    static int32 N=0;
    ++N;
    auto Key=[PC](FKey K,bool Down)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down ? IE_Pressed : IE_Released,FPlatformTime::Cycles64()));
    };
    if (N==60 || N==590) Key(EKeys::G,true);
    if (N==63 || N==593) Key(EKeys::G,false);
    if (N==620) Key(EKeys::W,true);
    if (N==670) Key(EKeys::W,false);
    if (N==700 && W->WorldType==EWorldType::Game) FPlatformMisc::RequestExit(false);
    if (N>700) return;
    auto* House=TLWHouse::FindStarter(*W);
    if (!House) return;
    const auto Transform=House->GetActorTransform();
    auto* Walker=Cast<ATLWExplorer>(P);
    auto* Car=Walker ? Walker->GetVehicle() : Cast<ALongWayVehiclePawn>(P);
    if (!Car) return;
    if (N%30==0)
        UE_LOG(LogTemp,Display,TEXT("WalkCheck %d walking %d local %s food %d water %d speed %.2f"),N,Walker!=nullptr,
            *Transform.InverseTransformPosition(P->GetActorLocation()).ToString(),Car->SupplyCount(ETLWWorldSupplyType::Food),
            Car->SupplyCount(ETLWWorldSupplyType::Water),Car->GetSpeedKmh());
    if (!Walker) return;
    static bool Moving=false;
    const FVector Pos=P->GetActorLocation();
    const auto Walk=[&](FVector Target)
    {
        const FVector Delta=Target-Pos;
        const bool ShouldMove=Delta.Size2D()>18;
        if (ShouldMove) PC->SetControlRotation(FRotator(0,Delta.Rotation().Yaw,0));
        if (Moving!=ShouldMove) Key(EKeys::W,ShouldMove);
        Moving=ShouldMove;
    };
    if (N<155) Walk(Transform.TransformPosition(FVector(0,230,0)));
    else if (N<240) Walk(Transform.TransformPosition(FVector(0,45,0)));
    else if (N<295) Walk(Transform.TransformPosition(FVector(65,35,0)));
    else if (N<385)
    {
        if (Moving) {Key(EKeys::W,false); Moving=false;}
        PC->SetControlRotation((Transform.TransformPosition(FVector(49,-43,88))-Walker->GetPawnViewLocation()).Rotation());
        if (N==340 || N==343) Key(EKeys::F,N==340);
    }
    else if (N<435) Walk(Transform.TransformPosition(FVector(0,45,0)));
    else if (N<525) Walk(Transform.TransformPosition(FVector(0,230,0)));
    else if (N<580) Walk(Car->GetActorLocation()+Car->GetActorRightVector()*220);
    else if (Moving) {Key(EKeys::W,false); Moving=false;}
}
const FDelegateHandle WalkHandle = FWorldDelegates::OnWorldPostActorTick.AddStatic(&WalkCheck);
}
#endif
