#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TLWSkySubsystem.generated.h"

class USkyAtmosphereComponent;

/** Keeps the prototype's atmosphere centred below the main local view on a flat route. */
UCLASS()
class THELONGWAY_API UTLWSkySubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

private:
    void FollowView(UWorld* World, ELevelTick TickType, float DeltaSeconds);

    TWeakObjectPtr<USkyAtmosphereComponent> Atmosphere;
    FDelegateHandle PostTick;
};
