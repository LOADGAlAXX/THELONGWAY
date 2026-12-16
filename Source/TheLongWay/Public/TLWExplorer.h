#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TLWWorldSupply.h"
#include "TLWExplorer.generated.h"

class ALongWayVehiclePawn;
class UCameraComponent;
class USurvivalHUDWidget;

/** The walker owns input while the parked vehicle retains inventory and survival state. */
UCLASS()
class THELONGWAY_API ATLWExplorer : public ACharacter
{
    GENERATED_BODY()

public:
    ATLWExplorer();

    void SetVehicle(ALongWayVehiclePawn* InVehicle);
    ALongWayVehiclePawn* GetVehicle() const { return Vehicle.Get(); }

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void NotifyControllerChanged() override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(Replicated)
    TObjectPtr<ALongWayVehiclePawn> Vehicle;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> Eyes;

    UPROPERTY(Transient)
    TObjectPtr<USurvivalHUDWidget> SurvivalHUD;

    void RefreshHUD();
    void MoveForward(float Value);
    void MoveRight(float Value);
    void Turn(float Value);
    void LookUp(float Value);
    void Eat();
    void Drink();
    void Heal();
    void Refuel();

    UFUNCTION(Server, Reliable)
    void ServerCollect();

    UFUNCTION(Server, Reliable)
    void ServerEnter();

    UFUNCTION(Server, Reliable)
    void ServerUseSupply(ETLWWorldSupplyType Type);
};
