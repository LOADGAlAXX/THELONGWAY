#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Components/BoxComponent.h"
#include "TLWWorldSupply.h"
#include "LongWayVehiclePawn.generated.h"

class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class USceneComponent;
class UStaticMesh;
class ATLWWorldSupply;
class USurvivalHUDWidget;
class ATLWExplorer;

UCLASS()
class THELONGWAY_API ALongWayVehiclePawn : public APawn
{
    GENERATED_BODY()

public:
    ALongWayVehiclePawn();

    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void NotifyControllerChanged() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    UFUNCTION(BlueprintCallable, Category="Vehicle")
    void Refuel(float Amount);

    UFUNCTION(BlueprintCallable, Category="Vehicle")
    void RepairEngine(float Amount);

    bool TryCollectOnFoot(ATLWExplorer* Walker);
    bool TryEnterVehicle(ATLWExplorer* Walker);
    void UseSupplyOnFoot(ETLWWorldSupplyType Type);
    ATLWWorldSupply* ReachableSupply(const ATLWExplorer* Walker) const;
    bool CanEnter(const ATLWExplorer* Walker) const;
    void RemoveStoredSupply(ATLWWorldSupply* Supply);

    USceneComponent* GetCargoAnchor() const { return CargoAnchor; }
    float GetSpeedKmh() const;
    float GetFuelLitres() const { return Fuel; }
    float GetFuelPercent() const { return MaximumFuel > 0 ? Fuel / MaximumFuel : 0.0f; }
    bool IsEngineRunning() const { return bEngineRunning; }
    int32 GetCargoCapacity() const { return CargoCapacity; }
    int32 SupplyCount(ETLWWorldSupplyType Type) const;
    float GetHealthPercent() const { return FMath::Clamp(Health / 100.0f, 0.0f, 1.0f); }
    float GetFoodPercent() const { return FMath::Clamp(Food / 100.0f, 0.0f, 1.0f); }
    float GetWaterPercent() const { return FMath::Clamp(Water / 100.0f, 0.0f, 1.0f); }

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(VisibleAnywhere, Category="Vehicle")
    TObjectPtr<UBoxComponent> Chassis;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<USpringArmComponent> CameraBoom;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> ThirdPersonCamera;

    UPROPERTY(VisibleAnywhere, Category="Camera")
    TObjectPtr<UCameraComponent> FirstPersonCamera;

    UPROPERTY(VisibleAnywhere, Category="Vehicle|Cargo")
    TObjectPtr<USceneComponent> CargoAnchor;

    UPROPERTY(VisibleAnywhere, Category="Vehicle|Visual")
    TObjectPtr<UStaticMeshComponent> VehicleVisual;

    UPROPERTY(VisibleInstanceOnly, Replicated, Category="Survival|Status", meta=(ClampMin="0.0", ClampMax="100.0"))
    float Health = 100.0f;

    UPROPERTY(VisibleInstanceOnly, Replicated, Category="Survival|Status", meta=(ClampMin="0.0", ClampMax="100.0"))
    float Food = 100.0f;

    UPROPERTY(VisibleInstanceOnly, Replicated, Category="Survival|Status", meta=(ClampMin="0.0", ClampMax="100.0"))
    float Water = 100.0f;

    UPROPERTY(EditDefaultsOnly, Category="Survival|Tuning", meta=(ClampMin="0.0"))
    float FoodDecayPerMinute = 100.f / 120.f;

    UPROPERTY(EditDefaultsOnly, Category="Survival|Tuning", meta=(ClampMin="0.0"))
    float WaterDecayPerMinute = 100.f / 90.f;

    UPROPERTY(EditDefaultsOnly, Category="Survival|Tuning", meta=(ClampMin="0.0"))
    float HungerHealthDamagePerMinute = 3.0f;

    UPROPERTY(EditDefaultsOnly, Category="Survival|Tuning", meta=(ClampMin="0.0"))
    float ThirstHealthDamagePerMinute = 6.0f;

    UPROPERTY(EditDefaultsOnly, Category="Survival|Tuning", meta=(ClampMin="0.0"))
    float FoodRestoredPerUnit = 35.0f;

    UPROPERTY(EditDefaultsOnly, Category="Survival|Tuning", meta=(ClampMin="0.0"))
    float WaterRestoredPerUnit = 40.0f;

    UPROPERTY(EditDefaultsOnly, Category="Survival|Tuning", meta=(ClampMin="0.0"))
    float HealthRestoredPerMedicalUnit = 50.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Visual")
    TArray<TObjectPtr<UStaticMesh>> VehicleVariants;

    UPROPERTY(ReplicatedUsing=OnRep_VehicleVariant, VisibleInstanceOnly, Category="Vehicle|Visual")
    int32 VehicleVariant = 0;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Cargo", meta=(ClampMin="1", ClampMax="8"))
    int32 CargoCapacity = 5;

    UPROPERTY(VisibleInstanceOnly, Replicated, Category="Vehicle|Cargo")
    TArray<TObjectPtr<ATLWWorldSupply>> StoredSupplies;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning")
    float EngineForce = 625000.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning", meta=(ClampMin="1.0"))
    float ForwardLimitKmh = 145.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning", meta=(ClampMin="1.0"))
    float ReverseLimitKmh = 28.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning", meta=(ClampMin="5.0", ClampMax="45.0"))
    float MaxSteerDegrees = 30.0f;

    // Axle coordinates come from the selected mesh in build_models.py.
    float WheelbaseCm = 250.0f;
    float RearAxleOffsetCm = 125.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning", meta=(ClampMin="100.0"))
    float BaseVehicleMassKg = 1250.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning", meta=(ClampMin="0.0"))
    float MaximumCargoMassKg = 250.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning")
    float MaximumFuel = 65.0f;

    UPROPERTY(EditDefaultsOnly, Category="Vehicle|Tuning")
    float LitresPer100Km = 16.0f;

    UPROPERTY(ReplicatedUsing=OnRep_Fuel, VisibleInstanceOnly, Category="Vehicle|Status")
    float Fuel = 65.0f;

    UPROPERTY(ReplicatedUsing=OnRep_EngineCondition, VisibleInstanceOnly, Category="Vehicle|Status")
    float EngineCondition = 100.0f;

    UPROPERTY(Replicated, VisibleInstanceOnly, Category="Vehicle|Status")
    bool bEngineRunning = true;

    UPROPERTY(ReplicatedUsing=OnRep_Parked, VisibleInstanceOnly, Category="Vehicle|Status")
    bool bParked = false;

    float LocalThrottle = 0.0f;
    float LocalSteering = 0.0f;
    float SmoothedSteering = 0.0f;
    bool bLocalHandbrake = false;
    bool bFirstPerson = false;
    UPROPERTY(Transient)
    TObjectPtr<USurvivalHUDWidget> SurvivalHUD;

    FTimerHandle SurvivalUpdateTimer;
    double LastSurvivalTime = 0.;

    UFUNCTION()
    void OnRep_Fuel();

    UFUNCTION()
    void OnRep_EngineCondition();

    UFUNCTION()
    void OnRep_Parked();

    UFUNCTION(Server, Unreliable)
    void ServerSetControls(float Throttle, float Steering, bool bHandbrake);

    UFUNCTION(Server, Reliable)
    void ServerSetEngineRunning(bool bRunning);

    UFUNCTION(Server, Reliable)
    void ServerExitVehicle();

    UFUNCTION(Server, Reliable)
    void ServerConsumeSupply(ETLWWorldSupplyType SupplyType);

    void InputThrottle(float Value);
    void InputSteering(float Value);
    void InputHandbrakePressed();
    void InputHandbrakeReleased();
    void ToggleCamera();
    void ToggleEngine();
    TWeakObjectPtr<ATLWExplorer> ParkedDriver;
    void OnConsumeFoodPressed();
    void OnConsumeWaterPressed();
    void OnUseMedicalPressed();
    void OnRefuelPressed();
    void UpdateSurvival();
    void ConsumeStoredSupply(ETLWWorldSupplyType SupplyType);
    void SetVehicleVisual();
    void EnsureLocalHUD();
    void UpdateCargoPhysics();

    UFUNCTION()
    void OnRep_VehicleVariant();
    void ApplyDrivingForces(float DeltaSeconds);
};
