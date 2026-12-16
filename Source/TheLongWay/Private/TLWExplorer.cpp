#include "TLWExplorer.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "LongWayVehiclePawn.h"
#include "Net/UnrealNetwork.h"
#include "SurvivalHUDWidget.h"
#include "UObject/ConstructorHelpers.h"

ATLWExplorer::ATLWExplorer()
{
    bReplicates = true;
    SetReplicateMovement(true);
    bUseControllerRotationYaw = true;
    GetCapsuleComponent()->InitCapsuleSize(30.f, 88.f);
    // Keep sweeps against doors, supplies and the car without applying physics impulses.
    GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    UCharacterMovementComponent* Movement = GetCharacterMovement();
    Movement->bEnablePhysicsInteraction = false;
    Movement->MaxWalkSpeed = 300.f;
    Movement->MaxStepHeight = 32.f;

    BaseEyeHeight = 76.f;
    Eyes = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(GetCapsuleComponent());
    Eyes->SetRelativeLocation(FVector(0, 0, BaseEyeHeight));
    Eyes->bUsePawnControlRotation = true;

    UStaticMeshComponent* Traveler = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Traveler"));
    Traveler->SetupAttachment(GetCapsuleComponent());
    Traveler->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Traveler->SetOwnerNoSee(true);
    Traveler->SetRelativeLocation(FVector(0, 0, -88.f));
    Traveler->SetRelativeRotation(FRotator(0, -90.f, 0));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(
        TEXT("/Game/TLW/Meshes/SM_TLW_Player_Traveler.SM_TLW_Player_Traveler"));
    if (Model.Succeeded()) Traveler->SetStaticMesh(Model.Object);
}

void ATLWExplorer::SetVehicle(ALongWayVehiclePawn* InVehicle)
{
    if (HasAuthority())
    {
        Vehicle = InVehicle;
        ForceNetUpdate();
    }
}

void ATLWExplorer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATLWExplorer, Vehicle);
}

void ATLWExplorer::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    // Reuse the project's W/S and A/D mappings when possession switches.
    Input->BindAxis(TEXT("Throttle"), this, &ATLWExplorer::MoveForward);
    Input->BindAxis(TEXT("Steering"), this, &ATLWExplorer::MoveRight);
    Input->BindAxisKey(EKeys::MouseX, this, &ATLWExplorer::Turn);
    Input->BindAxisKey(EKeys::MouseY, this, &ATLWExplorer::LookUp);
    Input->BindKey(EKeys::F, IE_Pressed, this, &ATLWExplorer::ServerCollect);
    Input->BindKey(EKeys::G, IE_Pressed, this, &ATLWExplorer::ServerEnter);
    Input->BindKey(EKeys::One, IE_Pressed, this, &ATLWExplorer::Eat);
    Input->BindKey(EKeys::Two, IE_Pressed, this, &ATLWExplorer::Drink);
    Input->BindKey(EKeys::Three, IE_Pressed, this, &ATLWExplorer::Heal);
    Input->BindKey(EKeys::Four, IE_Pressed, this, &ATLWExplorer::Refuel);
}

void ATLWExplorer::MoveForward(float Value) { AddMovementInput(GetActorForwardVector(), Value); }
void ATLWExplorer::MoveRight(float Value) { AddMovementInput(GetActorRightVector(), Value); }
void ATLWExplorer::Turn(float Value) { AddControllerYawInput(Value); }
// The project's legacy controller pitch scale is negative.
void ATLWExplorer::LookUp(float Value) { AddControllerPitchInput(-Value); }

void ATLWExplorer::Eat() { ServerUseSupply(ETLWWorldSupplyType::Food); }
void ATLWExplorer::Drink() { ServerUseSupply(ETLWWorldSupplyType::Water); }
void ATLWExplorer::Heal() { ServerUseSupply(ETLWWorldSupplyType::Medical); }
void ATLWExplorer::Refuel() { ServerUseSupply(ETLWWorldSupplyType::Fuel); }

void ATLWExplorer::ServerCollect_Implementation()
{
    if (Controller && IsValid(Vehicle)) Vehicle->TryCollectOnFoot(this);
}

void ATLWExplorer::ServerEnter_Implementation()
{
    if (Controller && IsValid(Vehicle)) Vehicle->TryEnterVehicle(this);
}

void ATLWExplorer::ServerUseSupply_Implementation(ETLWWorldSupplyType Type)
{
    if (Controller && IsValid(Vehicle) && Type <= ETLWWorldSupplyType::Medical)
    {
        Vehicle->UseSupplyOnFoot(Type);
    }
}

void ATLWExplorer::RefreshHUD()
{
    APlayerController* PC = Cast<APlayerController>(Controller);
    if (SurvivalHUD && SurvivalHUD->GetOwningPlayer() != PC)
    {
        SurvivalHUD->RemoveFromParent();
        SurvivalHUD = nullptr;
    }
    if (!PC || !PC->IsLocalPlayerController() || !PC->GetLocalPlayer()) return;
    if (!SurvivalHUD)
    {
        SurvivalHUD = CreateWidget<USurvivalHUDWidget>(PC, USurvivalHUDWidget::StaticClass());
    }
    if (SurvivalHUD && !SurvivalHUD->IsInViewport()) SurvivalHUD->AddToPlayerScreen(20);
}

void ATLWExplorer::NotifyControllerChanged()
{
    Super::NotifyControllerChanged();
    RefreshHUD();
}

void ATLWExplorer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (IsLocallyControlled() && (!SurvivalHUD || !SurvivalHUD->IsInViewport())) RefreshHUD();
}

void ATLWExplorer::EndPlay(const EEndPlayReason::Type Reason)
{
    if (SurvivalHUD)
    {
        SurvivalHUD->RemoveFromParent();
        SurvivalHUD = nullptr;
    }
    Super::EndPlay(Reason);
}
