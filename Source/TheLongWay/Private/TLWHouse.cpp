#include "TLWHouse.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    FName ColliderTagFor(const AActor& House)
    {
        return FName(*FString::Printf(TEXT("TLWHouseCollider_%s"), *House.GetName()));
    }
}

AActor* TLWHouse::FindStarter(UWorld& World)
{
    for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
    {
        if (It->GetActorLocation().SizeSquared2D() > FMath::Square(4000.0)) continue;
        const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
        if (Mesh && Mesh->GetName() == TEXT("SM_TLW_House_Interior_SingleStory")) return *It;
    }
    return nullptr;
}

void TLWHouse::Prepare(AActor& House)
{
    static const FName Ready(TEXT("TLWHouseCollision"));
    if (House.ActorHasTag(Ready)) return;
    UStaticMeshComponent* Model = Cast<UStaticMeshComponent>(House.GetRootComponent());
    if (!Model) return;

    // The imported convex hull seals the entrance. Replace it on this instance
    // only, preserving the original art and collision for all other assets.
    Model->SetMobility(EComponentMobility::Movable);
    if (House.GetActorRightVector().Y > 0.0)
    {
        // OBJ import mirrors Y. The authored starter originally faced away.
        House.AddActorLocalRotation(FRotator(0.0, 180.0, 0.0));
    }
    House.SetActorScale3D(FVector(1.6));
    // Disable the art mesh's collision after changing mobility and scale,
    // which re-register the component. Only the explicit boxes should block.
    Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    House.Tags.Add(Ready);

    // Keep the doorway and counter legible under the map's fixed exposure.
    if (House.GetWorld()->GetNetMode() != NM_DedicatedServer)
    {
        auto* Light = NewObject<UPointLightComponent>(&House);
        Light->SetupAttachment(Model);
        Light->SetRelativeLocation(FVector(58, 38, 206));
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetLightColor(FLinearColor(1.f, .79f, .56f));
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(5500.f);
        Light->SetAttenuationRadius(530.f);
        Light->SetCastShadows(true);
        Light->RegisterComponent();
    }

    // Spawn the blocking shapes as replicated static mesh actors. Runtime
    // UBoxComponents added to this map actor were not known to the client's
    // network GUID cache, so character movement corrections on the floor
    // could not resolve their movement base.
    if (House.HasAuthority())
    {
        if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
        {
            const FName ColliderTag = ColliderTagFor(House);
            const FTransform HouseTransform = House.GetActorTransform();
            UWorld* World = House.GetWorld();

            auto Box = [World, HouseTransform, ColliderTag, Cube](
                const FVector& Center, const FVector& Size)
            {
                const FTransform BoxTransform(
                    HouseTransform.GetRotation(),
                    HouseTransform.TransformPosition(Center),
                    HouseTransform.GetScale3D() * Size / 100.0);
                AStaticMeshActor* Collider = World->SpawnActorDeferred<AStaticMeshActor>(
                    AStaticMeshActor::StaticClass(), BoxTransform, nullptr, nullptr,
                    ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
                if (!Collider)
                {
                    return;
                }

                Collider->SetReplicates(true);
                UStaticMeshComponent* Mesh = Collider->GetStaticMeshComponent();
                Mesh->SetMobility(EComponentMobility::Movable);
                Mesh->SetStaticMesh(Cube);
                Mesh->SetVisibility(false, true);
                Mesh->SetCollisionProfileName(TEXT("BlockAll"));
                Mesh->SetCanEverAffectNavigation(false);
                Collider->SetReplicateMovement(true);
                Collider->FinishSpawning(BoxTransform);
                // The component is registered by FinishSpawning, so it is safe
                // to opt it into component replication for clients.
                Mesh->SetIsReplicated(true);
                Collider->Tags.Add(ColliderTag);
                Collider->ForceNetUpdate();
            };

            // In mesh coordinates, after the OBJ Y flip. A 76 x 147 cm door
            // becomes 121.6 x 235.2 cm at the same scale as the map's starter.
            Box({0,0,9}, {420,330,18});             // floor
            Box({0,0,280}, {430,344,18});           // ceiling
            Box({0,-158,125}, {420,14,250});        // back
            Box({-65,0,125}, {14,282,250});         // interior divider
            Box({91,-43,59}, {118,54,38});          // kitchen counter
            Box({-145,-74,114}, {60,35,158});       // shelves
            Box({0,158,207.5}, {76,14,85});         // lintel
            for (double Sign : {-1.0, 1.0})
            {
                Box({203*Sign,0,125}, {14,330,250});
                // Match the panels around each open window instead of filling the bay.
                Box({60*Sign,158,125}, {44,14,250});
                Box({181.5*Sign,158,125}, {47,14,250});
                Box({120*Sign,158,52.5}, {76,14,105});
                Box({120*Sign,158,207.5}, {76,14,85});
            }
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("Could not load the house collision cube mesh"));
        }
    }
}

void TLWHouse::Release(AActor& House)
{
    UWorld* World = House.GetWorld();
    if (!World)
    {
        return;
    }

    const FName ColliderTag = ColliderTagFor(House);
    TArray<AActor*> Colliders;
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (It->ActorHasTag(ColliderTag))
        {
            Colliders.Add(*It);
        }
    }
    for (AActor* Collider : Colliders)
    {
        if (IsValid(Collider))
        {
            Collider->Destroy();
        }
    }
}
