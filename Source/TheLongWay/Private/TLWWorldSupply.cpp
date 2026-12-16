#include "TLWWorldSupply.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "LongWayVehiclePawn.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "TLWHouse.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ATLWWorldSupply::ATLWWorldSupply()
{
    bReplicates = true;
    SetReplicateMovement(true);

    PhysicsBody = CreateDefaultSubobject<UBoxComponent>(TEXT("PhysicsBody"));
    RootComponent = PhysicsBody;
    PhysicsBody->SetBoxExtent(FVector(14.0f, 14.0f, 22.0f));
    PhysicsBody->SetCollisionProfileName(TEXT("PhysicsActor"));
    PhysicsBody->SetSimulatePhysics(true);

    SupplyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SupplyMesh"));
    SupplyMesh->SetupAttachment(RootComponent);
    SupplyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    SupplyMeshes.SetNum(4);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FoodMesh(TEXT("/Game/TLW/Models/SM_TLW_CannedFood.SM_TLW_CannedFood"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> WaterMesh(TEXT("/Game/TLW/Models/SM_TLW_WaterBottle.SM_TLW_WaterBottle"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FuelMesh(TEXT("/Game/TLW/Models/SM_TLW_FuelCan.SM_TLW_FuelCan"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> MedicalMesh(TEXT("/Game/TLW/Models/SM_TLW_Medkit.SM_TLW_Medkit"));
    if (FoodMesh.Succeeded()) SupplyMeshes[0] = FoodMesh.Object;
    if (WaterMesh.Succeeded()) SupplyMeshes[1] = WaterMesh.Object;
    if (FuelMesh.Succeeded()) SupplyMeshes[2] = FuelMesh.Object;
    if (MedicalMesh.Succeeded()) SupplyMeshes[3] = MedicalMesh.Object;
    AssignMeshForType();
}

void ATLWWorldSupply::BeginPlay()
{
    Super::BeginPlay();
    PhysicsBody->SetMassOverrideInKg(NAME_None, 1.5f, true);
    ResolveRandomSupplyType();
    AssignMeshForType();

    // World Partition may register the starter house after its four pickups.
    // Wait until the next tick to inspect the loaded static mesh actors.
    if (HasAuthority() && GetWorld()->GetMapName().EndsWith(TEXT("L_TLW_WorldGen_Prototype"))
        && FVector::DistSquared2D(GetActorLocation(), FVector(0,2000,0)) < FMath::Square(400.0))
    {
        GetWorldTimerManager().SetTimerForNextTick(this, &ATLWWorldSupply::ArrangeStarterSupply);
    }
}

void ATLWWorldSupply::ArrangeStarterSupply()
{
    if (GetAttachParentActor()) return;
    if (AActor* House = TLWHouse::FindStarter(*GetWorld()))
    {
        TLWHouse::Prepare(*House);
        PlaceInHouse(House->GetActorTransform());
    }
}

void ATLWWorldSupply::PlaceInHouse(const FTransform& House, bool bSecondCan)
{
    if (!HasAuthority() || GetAttachParentActor()) return;
    // Local dimensions from story_house() in build_models.py after OBJ Y flip.
    // The left room has no passage. Use only the reachable counter and floor
    // in the entry room, keeping the centre of the doorway clear.
    FVector Local;
    switch (SupplyType)
    {
    case ETLWWorldSupplyType::Water:   Local = FVector(49,-43,78); break;
    case ETLWWorldSupplyType::Food:    Local = FVector(82,-43,78); break;
    case ETLWWorldSupplyType::Medical: Local = FVector(123,-43,78); break;
    case ETLWWorldSupplyType::Fuel:    Local = FVector(bSecondCan ? 78 : 145,100,18); break;
    default: return;
    }
    bIndoors = true;
    OnRep_Indoors();
    // Imported house scale can differ from the physical size of the supplies.
    const UStaticMesh* Mesh = SupplyMesh->GetStaticMesh();
    const double PivotHeight = Mesh ? -Mesh->GetBoundingBox().Min.Z : PhysicsBody->GetScaledBoxExtent().Z;
    const FVector Position = House.TransformPosition(Local) + House.GetUnitAxis(EAxis::Z) * PivotHeight;
    SetActorLocationAndRotation(Position, House.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
    ForceNetUpdate();
}

void ATLWWorldSupply::OnRep_Indoors()
{
    // Keep stocked items stable on their shelves until the player takes them.
    if (bIndoors)
    {
        PhysicsBody->SetSimulatePhysics(false);
        PhysicsBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

void ATLWWorldSupply::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (HasAuthority())
    {
        if (ALongWayVehiclePawn* Vehicle = Cast<ALongWayVehiclePawn>(GetAttachParentActor()))
        {
            Vehicle->RemoveStoredSupply(this);
        }
    }
    Super::EndPlay(EndPlayReason);
}

float ATLWWorldSupply::GetCargoMassKg() const
{
    const float SafeAmount = FMath::Clamp(Amount, 0.0f, 10.0f);
    switch (SupplyType)
    {
    case ETLWWorldSupplyType::Food:
        return FMath::Clamp(0.45f + SafeAmount * 0.55f, 0.45f, 6.0f);
    case ETLWWorldSupplyType::Water:
        return FMath::Clamp(0.25f + SafeAmount * 1.0f, 0.25f, 10.0f);
    case ETLWWorldSupplyType::Fuel:
        // A can's shell plus the liquid remaining in it.
        return FMath::Clamp(4.0f + SafeAmount * 20.0f, 4.0f, 80.0f);
    case ETLWWorldSupplyType::Medical:
        return FMath::Clamp(1.0f + SafeAmount * 1.5f, 1.0f, 16.0f);
    case ETLWWorldSupplyType::Random:
    default:
        return 1.5f;
    }
}

void ATLWWorldSupply::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ResolveRandomSupplyType();
    AssignMeshForType();
}

void ATLWWorldSupply::ResolveRandomSupplyType()
{
    if (SupplyType != ETLWWorldSupplyType::Random)
    {
        return;
    }

    // The world position gives each PCG-spawned item a stable type across
    // generation and network peers, without needing mutable graph randomness.
    const FVector Location = GetActorLocation();
    const int32 Seed = HashCombine(
        HashCombine(GetTypeHash(FMath::RoundToInt(Location.X)), GetTypeHash(FMath::RoundToInt(Location.Y))),
        GetTypeHash(FMath::RoundToInt(Location.Z)));
    FRandomStream Stream(Seed);
    SupplyType = static_cast<ETLWWorldSupplyType>(Stream.RandRange(0, 3));
}

void ATLWWorldSupply::OnRep_SupplyType()
{
    AssignMeshForType();
}

void ATLWWorldSupply::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATLWWorldSupply, SupplyType);
    DOREPLIFETIME(ATLWWorldSupply, Amount);
    DOREPLIFETIME(ATLWWorldSupply, bIndoors);
}

void ATLWWorldSupply::AssignMeshForType()
{
    if (SupplyMeshes.IsValidIndex(static_cast<int32>(SupplyType)) && SupplyMeshes[static_cast<int32>(SupplyType)])
    {
        SupplyMesh->SetStaticMesh(SupplyMeshes[static_cast<int32>(SupplyType)]);
    }
    const FVector Extent = SupplyType == ETLWWorldSupplyType::Fuel ? FVector(25.0f, 20.0f, 22.0f) :
        (SupplyType == ETLWWorldSupplyType::Medical ? FVector(22.0f, 16.0f, 12.0f) : FVector(12.0f, 12.0f, 24.0f));
    PhysicsBody->SetBoxExtent(Extent);
}

bool ATLWWorldSupply::StoreInVehicle(ALongWayVehiclePawn* Vehicle, const FVector& RelativeCargoLocation)
{
    if (!HasAuthority() || !Vehicle || !Vehicle->HasAuthority() ||
        !PhysicsBody || !SupplyMesh || !Vehicle->GetCargoAnchor() || GetAttachParentActor())
    {
        return false;
    }

    PhysicsBody->SetSimulatePhysics(false);
    PhysicsBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SupplyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (!AttachToComponent(Vehicle->GetCargoAnchor(), FAttachmentTransformRules::KeepWorldTransform))
    {
        if (!bIndoors)
        {
            PhysicsBody->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            PhysicsBody->SetSimulatePhysics(true);
        }
        return false;
    }
    bIndoors = false;

    SetActorRelativeLocation(RelativeCargoLocation);
    SetActorRelativeRotation(FRotator::ZeroRotator);
    const FVector ChassisScale = Vehicle->GetRootComponent()->GetRelativeScale3D();
    SetActorRelativeScale3D(FVector(
        FMath::IsNearlyZero(ChassisScale.X) ? 1.0f : 1.0f / ChassisScale.X,
        FMath::IsNearlyZero(ChassisScale.Y) ? 1.0f : 1.0f / ChassisScale.Y,
        FMath::IsNearlyZero(ChassisScale.Z) ? 1.0f : 1.0f / ChassisScale.Z));
    SetOwner(Vehicle);
    ForceNetUpdate();
    return true;
}
