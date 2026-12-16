#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LongWayGameMode.generated.h"

UCLASS()
class THELONGWAY_API ALongWayGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ALongWayGameMode();

protected:
    virtual bool UpdatePlayerStartSpot(AController* Player, const FString& Portal, FString& OutErrorMessage) override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

private:
    bool bPreparedInitialVehicleStart = false;
};
