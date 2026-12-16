#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TLWWorldSupply.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

UENUM(BlueprintType)
enum class ETLWWorldSupplyType : uint8
{
    Food,
    Water,
    Fuel,
    Medical,
    Random
};

UCLASS()
class THELONGWAY_API ATLWWorldSupply : public AActor
{
    GENERATED_BODY()

public:
    ATLWWorldSupply();

    UFUNCTION(BlueprintCallable, Category="Supply")
    bool StoreInVehicle(class ALongWayVehiclePawn* Vehicle, const FVector& RelativeCargoLocation);

    float GetCargoMassKg() const;

    bool IsIndoor() const { return bIndoors; }
    void PlaceInHouse(const FTransform& House, bool bSecondCan = false);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Supply")
    TObjectPtr<UStaticMeshComponent> SupplyMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Supply")
    TObjectPtr<UBoxComponent> PhysicsBody;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing=OnRep_SupplyType, Category="Supply")
    ETLWWorldSupplyType SupplyType = ETLWWorldSupplyType::Random;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category="Supply", meta=(ClampMin="0.1", ClampMax="100"))
    float Amount = 1.0f;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void OnConstruction(const FTransform& Transform) override;

    UFUNCTION()
    void OnRep_SupplyType();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
    UPROPERTY(ReplicatedUsing=OnRep_Indoors)
    bool bIndoors = false;

    UFUNCTION()
    void OnRep_Indoors();

    void ArrangeStarterSupply();
    void AssignMeshForType();
    void ResolveRandomSupplyType();

    UPROPERTY()
    TArray<TObjectPtr<UStaticMesh>> SupplyMeshes;
};
