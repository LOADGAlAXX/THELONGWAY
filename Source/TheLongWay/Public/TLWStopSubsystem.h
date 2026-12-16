#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "TLWStopSubsystem.generated.h"

class ATLWWorldSupply;

/** Replicated landmark. Each supply remains its own independently collectable cargo actor. */
UCLASS()
class THELONGWAY_API ATLWStopStation : public AActor
{
    GENERATED_BODY()

public:
    ATLWStopStation();
};

UCLASS()
class THELONGWAY_API ATLWStopHouse : public ATLWStopStation
{
    GENERATED_BODY()

public:
    ATLWStopHouse();
    virtual void BeginPlay() override;
};

/** Only nearby stops have actors. Collected slots stay empty for this world session. */
UCLASS()
class THELONGWAY_API UTLWStopSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    /** Stop indices are one-based. All positions are absolute centimetres. */
    static int32 StopCount(const UWorld* World);
    static double StopX(int32 Index, const UWorld* World);
    static bool IsGasStation(int32 Index, const UWorld* World);
    static bool IsClearing(double X, double Y, const UWorld* World);

    /** Kilometres along the road, zero at a stop and negative beyond the last one. */
    static double NextStopKm(double X, const UWorld* World);

    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    struct FSite
    {
        double X;
        double Y;
        bool bStation;
    };

    static UTLWStopSubsystem* Layout(const UWorld* World);
    int32 Nearest(double X) const;
    TArray<FSite> Sites;
    int32 LayoutSeed = 0;

    struct FStop
    {
        TWeakObjectPtr<ATLWStopStation> Station;
        TArray<TWeakObjectPtr<ATLWWorldSupply>> Supplies;
    };

    void LoadStop(int32 Index);
    void UnloadStop(int32 Index, FStop& Stop);
    TWeakObjectPtr<AActor> StarterHouse;
    TMap<int32, FStop> Active;
    TMap<int32, uint8> Collected;
    float TimeUntilRefresh = 0.0f;
};
