#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TLWWorldSeed.generated.h"

/** A single authority chooses the map. A zero value means clients are still waiting. */
UCLASS()
class THELONGWAY_API ATLWGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    virtual void PostInitializeComponents() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    int32 GetWorldSeed() const { return WorldSeed; }

private:
    UPROPERTY(Replicated)
    int32 WorldSeed = 0;
};

namespace TLWWorldSeed
{
    THELONGWAY_API int32 Get(const UWorld* World);
}
