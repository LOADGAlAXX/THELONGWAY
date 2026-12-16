#include "LongWayVehiclePawn.h"
#include "TLWWorldSupply.h"
#include "TLWExplorer.h"
#include "EngineUtils.h"
#include "SurvivalHUDWidget.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

ALongWayVehiclePawn::ALongWayVehiclePawn()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);

    Chassis = CreateDefaultSubobject<UBoxComponent>(TEXT("Chassis"));
    RootComponent = Chassis;
    // Use a dedicated simple collision primitive instead of relying on the
    // engine cube mesh's cooked collision. Bounds cover the longest imported
    // vehicle (about 6.1m x 2.5m x 2.47m) with a small safety margin.
    Chassis->SetBoxExtent(FVector(315.0f, 130.0f, 130.0f));
    Chassis->SetSimulatePhysics(true);
    Chassis->SetCollisionProfileName(TEXT("PhysicsActor"));
    Chassis->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Chassis->SetCollisionResponseToAllChannels(ECR_Block);
    Chassis->SetLinearDamping(0.025f);
    Chassis->SetAngularDamping(1.8f);
    Chassis->BodyInstance.SetMassOverride(BaseVehicleMassKg);

    VehicleVisual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VehicleVisual"));
    VehicleVisual->SetupAttachment(Chassis);
    VehicleVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    // Imported car meshes have their origin at the bottom of the wheels. The
    // physics box is centered at the vehicle's center, so center the visuals
    // around that root while preserving their authored dimensions.
    VehicleVisual->SetRelativeLocation(FVector(0.0f, 0.0f, -123.5f));
    VehicleVisual->SetRelativeScale3D(FVector::OneVector);
    VehicleVariants.Reset();
    static ConstructorHelpers::FObjectFinder<UStaticMesh> WagonMesh(TEXT("/Game/TLW/Models/SM_TLW_RoadtripWagon.SM_TLW_RoadtripWagon"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CadillacMesh(TEXT("/Game/TLW/Models/SM_TLW_Cadillac_MillerMeteor_1959.SM_TLW_Cadillac_MillerMeteor_1959"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> EstateMesh(TEXT("/Game/TLW/Models/SM_TLW_1964_EstateWagon.SM_TLW_1964_EstateWagon"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PickupMesh(TEXT("/Game/TLW/Models/SM_TLW_1967_Pickup.SM_TLW_1967_Pickup"));
    if (WagonMesh.Succeeded()) VehicleVariants.Add(WagonMesh.Object);
    if (CadillacMesh.Succeeded()) VehicleVariants.Add(CadillacMesh.Object);
    if (EstateMesh.Succeeded()) VehicleVariants.Add(EstateMesh.Object);
    if (PickupMesh.Succeeded()) VehicleVariants.Add(PickupMesh.Object);

    CargoAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("CargoAnchor"));
    CargoAnchor->SetupAttachment(Chassis);
    // Keep stored items inside the rear half of the vehicle hull.
    CargoAnchor->SetRelativeLocation(FVector(-70.0f, 0.0f, -30.0f));

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength = 520.0f;
    CameraBoom->SetRelativeLocation(FVector(0.0f, 0.0f, 145.0f));
    CameraBoom->bUsePawnControlRotation = false;
    CameraBoom->bEnableCameraLag = true;
    CameraBoom->CameraLagSpeed = 8.0f;

    ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
    ThirdPersonCamera->SetupAttachment(CameraBoom);
    ThirdPersonCamera->SetActive(true);

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(RootComponent);
    FirstPersonCamera->SetRelativeLocation(FVector(70.0f, 0.0f, -12.0f));
    FirstPersonCamera->SetRelativeRotation(FRotator(-3.0f, 0.0f, 0.0f));
    FirstPersonCamera->SetActive(false);

    // Player vehicles are spawned and possessed by the game mode. This pawn
    // may also have existed as a fixed map actor in older levels; it must not
    // race the game mode for Player 0 when a new game starts.
    AutoPossessPlayer = EAutoReceiveInput::Disabled;
    Fuel = MaximumFuel;
}

void ALongWayVehiclePawn::BeginPlay()
{
    Super::BeginPlay();

    // The box slides on the ground. Keep its contact friction low so the tire
    // forces below control grip, including when pulling away in reverse.
    UPhysicalMaterial* Contact = NewObject<UPhysicalMaterial>(this);
    Contact->Friction = 0.02f;
    Contact->StaticFriction = 0.02f;
    Contact->bOverrideFrictionCombineMode = true;
    Contact->FrictionCombineMode = EFrictionCombineMode::Min;
    Contact->Restitution = 0.0f;
    Contact->bOverrideRestitutionCombineMode = true;
    Contact->RestitutionCombineMode = EFrictionCombineMode::Min;
    Chassis->SetPhysMaterialOverride(Contact);
    Chassis->SetUseCCD(true);

    if (HasAuthority())
    {
        Fuel = MaximumFuel;
        VehicleVariant = VehicleVariants.Num() > 0 ? FMath::RandRange(0, VehicleVariants.Num() - 1) : 0;
        LastSurvivalTime = GetWorld()->GetTimeSeconds();
        GetWorldTimerManager().SetTimer(SurvivalUpdateTimer, this, &ALongWayVehiclePawn::UpdateSurvival, 1.0f, true);
    }
    SetVehicleVisual();
    UpdateCargoPhysics();
    EnsureLocalHUD();
}

void ALongWayVehiclePawn::EndPlay(const EEndPlayReason::Type Reason)
{
    if (SurvivalHUD)
    {
        SurvivalHUD->RemoveFromParent();
        SurvivalHUD = nullptr;
    }
    Super::EndPlay(Reason);
}

void ALongWayVehiclePawn::NotifyControllerChanged()
{
    Super::NotifyControllerChanged();
    EnsureLocalHUD();
}

void ALongWayVehiclePawn::EnsureLocalHUD()
{
    APlayerController* PlayerController = Cast<APlayerController>(Controller);
    if (!PlayerController || !PlayerController->IsLocalPlayerController() ||
        (SurvivalHUD && SurvivalHUD->GetOwningPlayer() != PlayerController))
    {
        if (SurvivalHUD)
        {
            SurvivalHUD->RemoveFromParent();
            SurvivalHUD = nullptr;
        }
    }

    if (PlayerController && PlayerController->GetLocalPlayer() && !SurvivalHUD)
    {
        SurvivalHUD = CreateWidget<USurvivalHUDWidget>(PlayerController, USurvivalHUDWidget::StaticClass());
    }
    if (SurvivalHUD && !SurvivalHUD->IsInViewport())
    {
        SurvivalHUD->AddToPlayerScreen(20);
    }
}

float ALongWayVehiclePawn::GetSpeedKmh() const
{
    const FVector Velocity = Chassis ? Chassis->GetPhysicsLinearVelocity() : GetVelocity();
    return Velocity.Size() * 0.036f;
}

void ALongWayVehiclePawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (IsLocallyControlled() && (!SurvivalHUD || !SurvivalHUD->IsInViewport()))
    {
        EnsureLocalHUD();
    }

    if (!HasAuthority() && Chassis && bParked && Chassis->IsSimulatingPhysics())
    {
        // The owning client of a physics pawn does not always receive the
        // bRepPhysics transition, so mirror the replicated parked state here.
        Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Chassis->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        Chassis->SetSimulatePhysics(false);
        PostNetReceiveLocationAndRotation();
    }

    // The server owns the simulation and replicated movement is sent to clients.
    if (HasAuthority())
    {
        // A car at rest is parked (physics paused) so all peers receive the
        // same stationary transform. Wake it as soon as the driver can move.
        if (Chassis && !Chassis->IsSimulatingPhysics() && Controller && !ParkedDriver.IsValid()
            && FMath::Abs(LocalThrottle) > 0.01f && bEngineRunning
            && Fuel > 0.0f && EngineCondition > 0.0f)
        {
            Chassis->SetSimulatePhysics(true);
            Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
            Chassis->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
            bParked = false;
            ForceNetUpdate();
        }
        ApplyDrivingForces(DeltaSeconds);
    }
}

void ALongWayVehiclePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    PlayerInputComponent->BindAxis(TEXT("Throttle"), this, &ALongWayVehiclePawn::InputThrottle);
    PlayerInputComponent->BindAxis(TEXT("Steering"), this, &ALongWayVehiclePawn::InputSteering);
    PlayerInputComponent->BindAction(TEXT("Handbrake"), IE_Pressed, this, &ALongWayVehiclePawn::InputHandbrakePressed);
    PlayerInputComponent->BindAction(TEXT("Handbrake"), IE_Released, this, &ALongWayVehiclePawn::InputHandbrakeReleased);
    PlayerInputComponent->BindAction(TEXT("ToggleCamera"), IE_Pressed, this, &ALongWayVehiclePawn::ToggleCamera);
    PlayerInputComponent->BindAction(TEXT("ToggleEngine"), IE_Pressed, this, &ALongWayVehiclePawn::ToggleEngine);
    PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &ALongWayVehiclePawn::ServerExitVehicle);
    // Supplies remain physical cargo until explicitly consumed: 1 food, 2 water, 3 medical, 4 fuel.
    PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ALongWayVehiclePawn::OnConsumeFoodPressed);
    PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ALongWayVehiclePawn::OnConsumeWaterPressed);
    PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ALongWayVehiclePawn::OnUseMedicalPressed);
    PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ALongWayVehiclePawn::OnRefuelPressed);
}

void ALongWayVehiclePawn::InputThrottle(float Value)
{
    LocalThrottle = FMath::Clamp(Value, -1.0f, 1.0f);
    ServerSetControls(LocalThrottle, LocalSteering, bLocalHandbrake);
}

void ALongWayVehiclePawn::InputSteering(float Value)
{
    LocalSteering = FMath::Clamp(Value, -1.0f, 1.0f);
    ServerSetControls(LocalThrottle, LocalSteering, bLocalHandbrake);
}

void ALongWayVehiclePawn::InputHandbrakePressed()
{
    bLocalHandbrake = true;
    ServerSetControls(LocalThrottle, LocalSteering, true);
}

void ALongWayVehiclePawn::InputHandbrakeReleased()
{
    bLocalHandbrake = false;
    ServerSetControls(LocalThrottle, LocalSteering, false);
}

void ALongWayVehiclePawn::ToggleCamera()
{
    bFirstPerson = !bFirstPerson;
    FirstPersonCamera->SetActive(bFirstPerson);
    ThirdPersonCamera->SetActive(!bFirstPerson);
}

void ALongWayVehiclePawn::ToggleEngine()
{
    ServerSetEngineRunning(!bEngineRunning);
}

void ALongWayVehiclePawn::ServerExitVehicle_Implementation()
{
    APlayerController* PC = Cast<APlayerController>(Controller);
    if (!PC || GetSpeedKmh() > 2.f || ParkedDriver.IsValid()) return;

    // Prefer the shoulder. Reject blocked exits and unsupported drops.
    const FRotator Facing(0,GetActorRotation().Yaw,0);
    for (double Side : {1.,-1.})
    {
        const FVector Out = Facing.RotateVector(FVector(0,Side,0));
        const FVector Step = GetActorLocation()+Out*226.;
        FHitResult Floor;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ExitCar),false,this);
        if (!GetWorld()->LineTraceSingleByChannel(Floor,Step+FVector(0,0,50),Step-FVector(0,0,230),ECC_Visibility,Query)
            || Floor.ImpactNormal.Z < .75 || Floor.ImpactPoint.Z > Step.Z-55.) continue;
        const FVector Point = Floor.ImpactPoint+FVector(0,0,94);
        if (GetWorld()->SweepTestByChannel(Point-Out*58.,Point,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(31,88),Query)) continue;
        FActorSpawnParameters Args;
        Args.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
        auto* Walker = GetWorld()->SpawnActor<ATLWExplorer>(Point,Out.Rotation(),Args);
        if (!Walker) continue;
        Walker->SetVehicle(this);
        LocalThrottle = LocalSteering = SmoothedSteering = 0;
        bLocalHandbrake = true;
        ParkedDriver = Walker;
        PC->Possess(Walker);
        SetOwner(PC);
        PC->SetControlRotation(Out.Rotation());
        if (!PC->IsLocalController())
        {
            // SetControlRotation is local to this server. The remote player
            // must also turn to the side the character stepped out on.
            PC->ClientSetRotation(Out.Rotation(), false);
        }
        Chassis->SetSimulatePhysics(false);
        bParked = true;
        ForceNetUpdate();
        return;
    }
}

bool ALongWayVehiclePawn::CanEnter(const ATLWExplorer* Walker) const
{
    if (!Walker || Walker->GetVehicle()!=this || Controller) return false;
    const FVector Local = GetActorTransform().InverseTransformPosition(Walker->GetActorLocation());
    return FMath::Abs(Local.X)<360 && FMath::Abs(Local.Y)<320 && FMath::Abs(Local.Z)<140;
}

bool ALongWayVehiclePawn::TryEnterVehicle(ATLWExplorer* Walker)
{
    if (!HasAuthority() || !CanEnter(Walker) || ParkedDriver.Get()!=Walker) return false;
    AController* PC = Walker->GetController();
    if (!PC) return false;
    Chassis->SetSimulatePhysics(true);
    Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
    Chassis->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    bParked = false;
    ParkedDriver.Reset();
    bLocalHandbrake = false;
    PC->Possess(this);
    UpdateCargoPhysics();
    Walker->Destroy();
    ForceNetUpdate();
    return true;
}

void ALongWayVehiclePawn::UseSupplyOnFoot(ETLWWorldSupplyType Type)
{
    if (!HasAuthority() || !ParkedDriver.IsValid()) return;
    if (Type == ETLWWorldSupplyType::Fuel && !CanEnter(ParkedDriver.Get())) return;
    ConsumeStoredSupply(Type);
}

void ALongWayVehiclePawn::OnConsumeFoodPressed()
{
    if (HasAuthority()) ConsumeStoredSupply(ETLWWorldSupplyType::Food);
    else ServerConsumeSupply(ETLWWorldSupplyType::Food);
}

void ALongWayVehiclePawn::OnConsumeWaterPressed()
{
    if (HasAuthority()) ConsumeStoredSupply(ETLWWorldSupplyType::Water);
    else ServerConsumeSupply(ETLWWorldSupplyType::Water);
}

void ALongWayVehiclePawn::OnUseMedicalPressed()
{
    if (HasAuthority()) ConsumeStoredSupply(ETLWWorldSupplyType::Medical);
    else ServerConsumeSupply(ETLWWorldSupplyType::Medical);
}

void ALongWayVehiclePawn::OnRefuelPressed()
{
    if (HasAuthority()) ConsumeStoredSupply(ETLWWorldSupplyType::Fuel);
    else ServerConsumeSupply(ETLWWorldSupplyType::Fuel);
}

int32 ALongWayVehiclePawn::SupplyCount(ETLWWorldSupplyType Type) const
{
    int32 Count = 0;
    for (const ATLWWorldSupply* Item : StoredSupplies)
    {
        if (IsValid(Item) && Item->SupplyType == Type) ++Count;
    }
    return Count;
}

void ALongWayVehiclePawn::ServerConsumeSupply_Implementation(ETLWWorldSupplyType SupplyType)
{
    ConsumeStoredSupply(SupplyType);
}

void ALongWayVehiclePawn::ConsumeStoredSupply(ETLWWorldSupplyType SupplyType)
{
    if (!HasAuthority() || SupplyType == ETLWWorldSupplyType::Random)
    {
        return;
    }

    for (int32 Index = 0; Index < StoredSupplies.Num(); ++Index)
    {
        ATLWWorldSupply* Supply = StoredSupplies[Index];
        if (!IsValid(Supply) || Supply->SupplyType != SupplyType)
        {
            continue;
        }

        const float Units = FMath::Max(0.0f, Supply->Amount);
        bool bConsumed = false;
        switch (SupplyType)
        {
        case ETLWWorldSupplyType::Fuel:
            if (Fuel < MaximumFuel && Units > 0.0f)
            {
                Refuel(20.0f * Units);
                bConsumed = true;
            }
            break;
        case ETLWWorldSupplyType::Food:
            if (Food < 100.0f)
            {
                Food = FMath::Clamp(Food + FoodRestoredPerUnit * Units, 0.0f, 100.0f);
                bConsumed = true;
            }
            break;
        case ETLWWorldSupplyType::Water:
            if (Water < 100.0f)
            {
                Water = FMath::Clamp(Water + WaterRestoredPerUnit * Units, 0.0f, 100.0f);
                bConsumed = true;
            }
            break;
        case ETLWWorldSupplyType::Medical:
            if (Health < 100.0f)
            {
                Health = FMath::Clamp(Health + HealthRestoredPerMedicalUnit * Units, 0.0f, 100.0f);
                bConsumed = true;
            }
            break;
        default:
            break;
        }

        if (bConsumed)
        {
            // EndPlay removes it from StoredSupplies and recomputes cargo mass.
            Supply->Destroy();
            ForceNetUpdate();
        }
        return;
    }
}

void ALongWayVehiclePawn::UpdateSurvival()
{
    if (!HasAuthority())
    {
        return;
    }

    // Use simulated time so pauses do not drain resources. Only charge
    // starvation damage for the portion of the interval spent empty.
    const double Now = GetWorld()->GetTimeSeconds();
    const float Minutes = FMath::Max(0., Now - LastSurvivalTime) / 60.;
    LastSurvivalTime = Now;
    const auto Drain = [Minutes](float& Level, float Rate)
    {
        if (Level <= 0.f) return Minutes;
        if (Rate <= 0.f) return 0.f;
        const float EmptyMinutes = FMath::Max(0.f, Minutes - Level / Rate);
        Level = FMath::Max(0.f, Level - Rate * Minutes);
        return EmptyMinutes;
    };
    const float Hungry = Drain(Food, FoodDecayPerMinute);
    const float Thirsty = Drain(Water, WaterDecayPerMinute);
    Health = FMath::Max(0.f, Health - Hungry * HungerHealthDamagePerMinute
        - Thirsty * ThirstHealthDamagePerMinute);
}

void ALongWayVehiclePawn::SetVehicleVisual()
{
    if (VehicleVisual && VehicleVariants.IsValidIndex(VehicleVariant))
    {
        VehicleVisual->SetStaticMesh(VehicleVariants[VehicleVariant]);
        VehicleVisual->SetVisibility(VehicleVariants[VehicleVariant] != nullptr, true);

        // Identify the mesh directly so missing assets cannot shift the axle data.
        const FName Model = VehicleVisual->GetStaticMesh() ? VehicleVisual->GetStaticMesh()->GetFName() : NAME_None;
        const bool bCoach = Model == FName(TEXT("SM_TLW_Cadillac_MillerMeteor_1959"));
        const bool bEstate = Model == FName(TEXT("SM_TLW_1964_EstateWagon"));
        const bool bPickup = Model == FName(TEXT("SM_TLW_1967_Pickup"));
        RearAxleOffsetCm = bCoach ? 171.f : bEstate ? 155.f : bPickup ? 170.f : 125.f;
        const float FrontAxleOffsetCm = bCoach ? 177.f : bEstate ? 166.f : bPickup ? 164.f : 125.f;
        WheelbaseCm = FrontAxleOffsetCm + RearAxleOffsetCm;
    }
}

void ALongWayVehiclePawn::OnRep_VehicleVariant()
{
    SetVehicleVisual();
}

ATLWWorldSupply* ALongWayVehiclePawn::ReachableSupply(const ATLWExplorer* Walker) const
{
    if (!Walker || Walker->GetVehicle()!=this) return nullptr;
    FVector Eye;
    FRotator View;
    Walker->GetActorEyesViewPoint(Eye,View);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CollectItem),false,Walker);
    ATLWWorldSupply* Best = nullptr;
    double Score = -1.;
    for (TActorIterator<ATLWWorldSupply> It(GetWorld()); It; ++It)
    {
        if (It->GetAttachParentActor()) continue;
        const FVector Target = It->GetActorLocation()+FVector(0,0,10);
        const FVector Delta = Target-Eye;
        const double Distance = Delta.Size();
        if (Distance > 205.) continue;
        const double Aim = FVector::DotProduct(View.Vector(), Delta.GetSafeNormal());
        if (Aim < .45 || Aim-Distance*.001 < Score) continue;
        FHitResult Hit;
        if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target,ECC_Visibility,Query) && Hit.GetActor()!=*It) continue;
        Score = Aim-Distance*.001;
        Best = *It;
    }
    return Best;
}

bool ALongWayVehiclePawn::TryCollectOnFoot(ATLWExplorer* Walker)
{
    if (!HasAuthority() || ParkedDriver.Get()!=Walker || StoredSupplies.Num()>=CargoCapacity) return false;
    ATLWWorldSupply* Closest = ReachableSupply(Walker);
    if (!Closest) return false;

    const int32 Slot = StoredSupplies.Num();
    // Three items sit along the first row; the remaining two sit above it.
    // Coordinates are in CargoAnchor space, so keep them small because the
    // scaled chassis parent transforms their positions as well as their scale.
    const bool bUpperRow = Slot >= 3;
    const int32 RowSlot = bUpperRow ? Slot - 3 : Slot;
    const int32 RowCount = bUpperRow ? 2 : 3;
    const float YOffset = (RowSlot - (RowCount - 1) * 0.5f) * 20.0f;
    const FVector CargoPosition(-5.0f, YOffset, bUpperRow ? 25.0f : 8.0f);
    if (!Closest->StoreInVehicle(this, CargoPosition)) return false;
    Closest->SetOwner(this);
    StoredSupplies.Add(Closest);
    UpdateCargoPhysics();
    return true;
}

void ALongWayVehiclePawn::RemoveStoredSupply(ATLWWorldSupply* Supply)
{
    if (!HasAuthority() || !Supply) return;
    if (StoredSupplies.RemoveSingle(Supply) > 0)
    {
        UpdateCargoPhysics();
    }
}

void ALongWayVehiclePawn::UpdateCargoPhysics()
{
    if (!HasAuthority() || !Chassis) return;

    float CargoMassKg = 0.0f;
    FVector WeightedCargoCenter = FVector::ZeroVector;
    for (int32 Index = StoredSupplies.Num() - 1; Index >= 0; --Index)
    {
        ATLWWorldSupply* Supply = StoredSupplies[Index];
        if (!IsValid(Supply))
        {
            StoredSupplies.RemoveAtSwap(Index);
            continue;
        }

        const float MassKg = FMath::Max(0.0f, Supply->GetCargoMassKg());
        const FVector LocalPosition = Chassis->GetComponentTransform().InverseTransformPosition(Supply->GetActorLocation());
        CargoMassKg += MassKg;
        WeightedCargoCenter += LocalPosition * MassKg;
    }

    CargoMassKg = FMath::Min(CargoMassKg, MaximumCargoMassKg);
    const float TotalMassKg = BaseVehicleMassKg + CargoMassKg;
    Chassis->SetMassOverrideInKg(NAME_None, TotalMassKg, true);

    // Keep an unladen car's center of mass low, then let stored supplies shift
    // it toward the cargo bay without allowing an unstable extreme offset.
    FVector CenterOfMass = FVector(0.0f, 0.0f, -12.0f);
    if (CargoMassKg > KINDA_SMALL_NUMBER)
    {
        const FVector CargoCenter = WeightedCargoCenter / FMath::Max(CargoMassKg, KINDA_SMALL_NUMBER);
        const float CargoFraction = CargoMassKg / TotalMassKg;
        CenterOfMass = FMath::Lerp(CenterOfMass, CargoCenter, CargoFraction);
    }
    CenterOfMass.X = FMath::Clamp(CenterOfMass.X, -55.0f, 55.0f);
    CenterOfMass.Y = FMath::Clamp(CenterOfMass.Y, -30.0f, 30.0f);
    CenterOfMass.Z = FMath::Clamp(CenterOfMass.Z, -35.0f, 20.0f);
    Chassis->SetCenterOfMass(CenterOfMass, NAME_None);
}

void ALongWayVehiclePawn::ServerSetControls_Implementation(float Throttle, float Steering, bool bHandbrake)
{
    if (!Controller) return;
    LocalThrottle = FMath::Clamp(Throttle, -1.0f, 1.0f);
    LocalSteering = FMath::Clamp(Steering, -1.0f, 1.0f);
    bLocalHandbrake = bHandbrake;
}

void ALongWayVehiclePawn::ServerSetEngineRunning_Implementation(bool bRunning)
{
    bEngineRunning = bRunning && Fuel > 0.0f && EngineCondition > 0.0f;
}

void ALongWayVehiclePawn::ApplyDrivingForces(float DeltaSeconds)
{
    if (!Chassis || !Chassis->IsSimulatingPhysics() || DeltaSeconds <= SMALL_NUMBER)
    {
        return;
    }

    // Only apply tire forces when the underside is close to the ground.
    const FVector Up = GetActorUpVector();
    const FVector Center = GetActorLocation();
    const FVector ProbeEnd = Center - Up * (Chassis->GetScaledBoxExtent().Z + 24.0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(VehicleGround), false, this);
    FHitResult GroundHit;
    if (Up.Z < 0.5
        || !GetWorld()->LineTraceSingleByChannel(GroundHit, Center, ProbeEnd, ECC_Visibility, Query))
    {
        return;
    }

    const FVector Velocity = Chassis->GetPhysicsLinearVelocity();
    const FVector Forward = GetActorForwardVector();
    const FVector Right = GetActorRightVector();
    const float Speed = FVector::DotProduct(Velocity, Forward);
    const float AbsSpeed = FMath::Abs(Speed);
    const float Input = FMath::Abs(LocalThrottle);

    // Once the chassis has actually settled on its tires and nobody is asking
    // for movement, stop integrating physics. A simulating client proxy has no
    // tire forces and used to keep sliding downhill independently of the server.
    const bool bSupportedByWorld =
        !GroundHit.GetActor() || !GroundHit.GetActor()->IsA<APawn>();
    const bool bTouchingGround =
        GroundHit.Distance <= Chassis->GetScaledBoxExtent().Z + 6.0f;
    if (bSupportedByWorld && bTouchingGround && Input <= 0.01f && Velocity.Size() < 2.0f)
    {
        Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Chassis->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        Chassis->SetSimulatePhysics(false);
        bParked = true;
        ForceNetUpdate();
        return;
    }

    const bool bBraking = LocalThrottle * Speed < 0.0f && AbsSpeed > 5.0f;
    const bool bPowered = bEngineRunning && Fuel > 0.0f && EngineCondition > 0.0f;
    float Acceleration = 0.0f;
    if (bLocalHandbrake || bBraking || !bPowered || Input < 0.01f)
    {
        // Opposite throttle brakes to a stop before it engages the other gear.
        const float Deceleration = bLocalHandbrake ? 950.0f : (bBraking ? 800.0f * Input : 55.0f);
        Acceleration = FMath::Clamp(-Speed / DeltaSeconds, -Deceleration, Deceleration);
    }
    else
    {
        const bool bReverse = LocalThrottle < 0.0f;
        const float Limit = (bReverse ? ReverseLimitKmh : ForwardLimitKmh) / 0.036f;
        const float Condition = FMath::Lerp(0.25f, 1.0f, EngineCondition / 100.0f);
        const float Power = EngineForce / Chassis->GetMass() * Condition * (bReverse ? 0.65f : 1.0f);
        const float Drive = Power * Input * FMath::Max(0.0f, 1.0f - 0.7f * AbsSpeed / Limit);
        // Taper drive near the speed limit and use engine braking downhill.
        Acceleration = FMath::Sign(LocalThrottle) * FMath::Clamp((Limit - AbsSpeed) * 2.0f, -300.0f, Drive);

        // Driven distance in centimetres. A 20 L can covers the longest 100 km leg.
        const float TravelLitres = AbsSpeed * LitresPer100Km / 10000000.0f;
        Fuel = FMath::Max(0.0f, Fuel - FMath::Max(TravelLitres, Input * 0.0004f) * DeltaSeconds);
        if (Fuel <= 0.0f)
        {
            bEngineRunning = false;
        }
    }

    // Bicycle model. Reduce available steering lock with speed before applying
    // input so a small correction never produces the full highway turn rate.
    const float TurnIn = FMath::GetMappedRangeValueClamped(
        FVector2D(350.f, 2200.f), FVector2D(3.2f, 1.8f), AbsSpeed);
    const float Rate = FMath::Abs(LocalSteering) < FMath::Abs(SmoothedSteering) ? 5.f : TurnIn;
    SmoothedSteering = FMath::FInterpConstantTo(SmoothedSteering, LocalSteering, DeltaSeconds, Rate);
    const float MaxTangent = FMath::Tan(FMath::DegreesToRadians(MaxSteerDegrees));
    const float LateralDemand = Speed * Speed * MaxTangent / WheelbaseCm;
    const float AvailableLock = FMath::Atan(MaxTangent / FMath::Sqrt(1.f + FMath::Square(LateralDemand / 680.f)));
    const float TargetYaw = Speed * FMath::Tan(AvailableLock * SmoothedSteering) / WheelbaseCm;
    const float Yaw = FVector::DotProduct(Chassis->GetPhysicsAngularVelocityInRadians(), Up);
    const float YawAcceleration = (TargetYaw - Yaw) * FMath::Min(10.f, 1.f / DeltaSeconds)
        + Chassis->GetAngularDamping() * TargetYaw;
    if (!FMath::IsNearlyZero(YawAcceleration))
    {
        Chassis->AddTorqueInRadians(Up * YawAcceleration, NAME_None, true);
    }

    // The rear axle tracks the road while the chassis centre swings around
    // it. Signed yaw keeps the pivot at the rear when reversing as well.
    const float SideSpeed = FVector::DotProduct(Velocity, Right);
    const float RearSlip = SideSpeed - RearAxleOffsetCm * Yaw;
    const float Grip = bLocalHandbrake ? 270.0f : 880.0f;
    const float Response = FMath::Min(1.0f / DeltaSeconds, bLocalHandbrake ? 3.0f : 12.0f);
    const float Lateral = FMath::Clamp(Speed * Yaw - RearSlip * Response, -Grip, Grip);
    // Compensate for rotation of the local velocity frame during a turn.
    Acceleration -= FMath::Clamp(SideSpeed * Yaw, -Grip, Grip);
    if (Acceleration != 0.0f || Lateral != 0.0f)
    {
        Chassis->AddForce(Forward * Acceleration + Right * Lateral, NAME_None, true);
    }
}

void ALongWayVehiclePawn::Refuel(float Amount)
{
    if (HasAuthority() && Amount > 0.0f)
    {
        Fuel = FMath::Clamp(Fuel + Amount, 0.0f, MaximumFuel);
    }
}

void ALongWayVehiclePawn::RepairEngine(float Amount)
{
    if (HasAuthority() && Amount > 0.0f)
    {
        EngineCondition = FMath::Clamp(EngineCondition + Amount, 0.0f, 100.0f);
    }
}

void ALongWayVehiclePawn::OnRep_Fuel() {}
void ALongWayVehiclePawn::OnRep_EngineCondition() {}

void ALongWayVehiclePawn::OnRep_Parked()
{
    if (HasAuthority() || !Chassis)
    {
        return;
    }

    if (bParked)
    {
        Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Chassis->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        Chassis->SetSimulatePhysics(false);
        // The owning client of a physics pawn may not receive the normal
        // simulated-proxy snap, so apply the latest replicated target here.
        PostNetReceiveLocationAndRotation();
    }
    else if (!Chassis->IsSimulatingPhysics())
    {
        Chassis->SetSimulatePhysics(true);
        Chassis->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Chassis->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
    }
}

void ALongWayVehiclePawn::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ALongWayVehiclePawn, StoredSupplies, COND_OwnerOnly);
    DOREPLIFETIME(ALongWayVehiclePawn, Fuel);
    DOREPLIFETIME(ALongWayVehiclePawn, EngineCondition);
    DOREPLIFETIME(ALongWayVehiclePawn, bEngineRunning);
    DOREPLIFETIME(ALongWayVehiclePawn, VehicleVariant);
    DOREPLIFETIME(ALongWayVehiclePawn, Health);
    DOREPLIFETIME(ALongWayVehiclePawn, Food);
    DOREPLIFETIME(ALongWayVehiclePawn, Water);
    DOREPLIFETIME(ALongWayVehiclePawn, bParked);
}
