#include "LongWayGameMode.h"
#include "TLWWorldSeed.h"
#include "LongWayVehiclePawn.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Engine/EngineTypes.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    APlayerStart* SpawnFallbackPlayerStart(UWorld* World, const APlayerStart* Template)
    {
        if (!World || !Template)
        {
            return nullptr;
        }

        // Keep extra cars on or beside the road and clear of the first car.
        // Terrain collision may not be streamed yet during login, so a
        // candidate without a ground hit still gets the start's road height
        // and the car settles onto the road once the terrain streams in.
        static const FVector2D CandidateOffsets[] = {
            FVector2D(900.0, 0.0), FVector2D(-900.0, 0.0),
            FVector2D(1600.0, 0.0), FVector2D(-1600.0, 0.0),
            FVector2D(0.0, -900.0)
        };

        const FTransform BaseTransform = Template->GetActorTransform();
        const FVector BaseLocation = BaseTransform.GetLocation();
        FRotator BaseRotation = BaseTransform.Rotator();
        BaseRotation.Pitch = 0.0f;
        BaseRotation.Roll = 0.0f;

        for (const FVector2D& Offset : CandidateOffsets)
        {
            const FVector Candidate = BaseTransform.TransformPosition(FVector(Offset.X, Offset.Y, 0.0));
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FallbackPlayerStart), false);

            FHitResult Ground;
            const bool bHasGround = World->LineTraceSingleByProfile(
                Ground, Candidate + FVector(0.0, 0.0, 2000.0), Candidate - FVector(0.0, 0.0, 5000.0),
                FName(TEXT("BlockAll")), Query);
            FVector SpawnLocation = Candidate;
            if (bHasGround)
            {
                if (Ground.ImpactNormal.Z < 0.8
                    || FMath::Abs(Ground.ImpactPoint.Z - BaseLocation.Z) > 250.0
                    || (Ground.GetActor() && Ground.GetActor()->IsA<APawn>()))
                {
                    continue;
                }

                SpawnLocation.Z = Ground.ImpactPoint.Z + 150.0;
                if (World->SweepTestByChannel(
                        SpawnLocation, SpawnLocation, FQuat::Identity, ECC_Pawn,
                        FCollisionShape::MakeBox(FVector(230.0, 100.0, 100.0)), Query))
                {
                    continue;
                }
            }
            else if (World->SweepTestByChannel(
                    SpawnLocation, SpawnLocation, FQuat::Identity, ECC_Pawn,
                    FCollisionShape::MakeBox(FVector(230.0, 100.0, 100.0)), Query))
            {
                continue;
            }

            FActorSpawnParameters Parameters;
            Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            if (APlayerStart* Start = World->SpawnActor<APlayerStart>(
                    APlayerStart::StaticClass(), FTransform(BaseRotation, SpawnLocation), Parameters))
            {
                UE_LOG(LogTemp, Display, TEXT("Spawned fallback PlayerStart at %s"), *SpawnLocation.ToString());
                return Start;
            }
        }

        return nullptr;
    }

    void EnsurePlayerStarts(UWorld* World, const AController* JoiningPlayer)
    {
        if (!World)
        {
            return;
        }

        // PlayerStart selection runs from UpdatePlayerStartSpot (during login)
        // before HandleStartingNewPlayer. Count the joining controller here so
        // every player has a start before the engine caches that player's
        // StartSpot and spawns its pawn.
        int32 PlayerCount = 0;
        bool bCountsJoiningPlayer = false;
        for (TActorIterator<APlayerController> It(World); It; ++It)
        {
            ++PlayerCount;
            if (*It == JoiningPlayer)
            {
                bCountsJoiningPlayer = true;
            }
        }
        if (!bCountsJoiningPlayer)
        {
            ++PlayerCount;
        }

        TArray<AActor*> FoundStarts;
        UGameplayStatics::GetAllActorsOfClass(World, APlayerStart::StaticClass(), FoundStarts);
        TArray<APlayerStart*> Starts;
        for (AActor* Actor : FoundStarts)
        {
            if (APlayerStart* Start = Cast<APlayerStart>(Actor))
            {
                Starts.Add(Start);
            }
        }

        while (Starts.Num() < PlayerCount && Starts.Num() > 0)
        {
            APlayerStart* Start = SpawnFallbackPlayerStart(World, Starts[0]);
            if (!Start)
            {
                break;
            }
            Starts.Add(Start);
        }

        if (Starts.Num() < PlayerCount)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("Could not provide a PlayerStart for player %d (%d starts available)"),
                PlayerCount, Starts.Num());
        }
    }
}

ALongWayGameMode::ALongWayGameMode()
{
    DefaultPawnClass = ALongWayVehiclePawn::StaticClass();
    GameStateClass = ATLWGameState::StaticClass();
}

bool ALongWayGameMode::UpdatePlayerStartSpot(AController* Player, const FString& Portal, FString& OutErrorMessage)
{
    EnsurePlayerStarts(GetWorld(), Player);
    return Super::UpdatePlayerStartSpot(Player, Portal, OutErrorMessage);
}

void ALongWayGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    if (!bPreparedInitialVehicleStart && GetWorld())
    {
        bPreparedInitialVehicleStart = true;

        TArray<AActor*> ExistingPlayerStarts;
        UGameplayStatics::GetAllActorsOfClass(GetWorld(), APlayerStart::StaticClass(), ExistingPlayerStarts);
        const bool bHasPlayerStart = ExistingPlayerStarts.Num() > 0;

        ALongWayVehiclePawn* LegacyPlacedVehicle = nullptr;
        TArray<AActor*> ExistingVehiclePawns;
        UGameplayStatics::GetAllActorsOfClass(GetWorld(), ALongWayVehiclePawn::StaticClass(), ExistingVehiclePawns);
        for (AActor* ExistingActor : ExistingVehiclePawns)
        {
            ALongWayVehiclePawn* ExistingVehicle = Cast<ALongWayVehiclePawn>(ExistingActor);
            if (ExistingVehicle)
            {
                LegacyPlacedVehicle = ExistingVehicle;
                break;
            }
        }

        // Existing prototype maps serialized AutoPossessPlayer=Player0 on
        // this actor. That instance override survives changing the class
        // default, so it can already be possessed before this callback. Use
        // it as a transform marker regardless of possession state, then
        // unpossess and destroy every legacy pawn before GameMode restarts.
        if (!bHasPlayerStart && LegacyPlacedVehicle)
        {
            FTransform SpawnTransform = LegacyPlacedVehicle->GetActorTransform();
            FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(InitialVehicleSpawnGround), false);
            for (AActor* ExistingActor : ExistingVehiclePawns)
            {
                if (ExistingActor)
                {
                    QueryParams.AddIgnoredActor(ExistingActor);
                }
            }

            const FVector MarkerLocation = SpawnTransform.GetLocation();
            const FVector TraceStart = MarkerLocation + FVector(0.0f, 0.0f, 5000.0f);
            const FVector TraceEnd = MarkerLocation - FVector(0.0f, 0.0f, 5000.0f);
            FHitResult GroundHit;
            if (GetWorld()->LineTraceSingleByProfile(
                    GroundHit, TraceStart, TraceEnd, FName(TEXT("BlockAll")), QueryParams))
            {
                // The chassis collision cube is 250cm tall; center its bottom
                // just above the sampled terrain so the vehicle doesn't start
                // intersecting the landscape and get ejected or fall through.
                FVector SafeLocation = MarkerLocation;
                SafeLocation.Z = GroundHit.ImpactPoint.Z + 140.0f;
                SpawnTransform.SetLocation(SafeLocation);
            }
            else
            {
                SpawnTransform.AddToTranslation(FVector(0.0f, 0.0f, 100.0f));
            }

            FActorSpawnParameters SpawnParameters;
            SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            GetWorld()->SpawnActor<APlayerStart>(
                APlayerStart::StaticClass(),
                SpawnTransform,
                SpawnParameters);
        }

        // Remove any old fixed player pawn before GameMode spawns the new
        // pawn. The first server player gets the map start transform above;
        // subsequent starts use the level's PlayerStart actors normally.
        TArray<ALongWayVehiclePawn*> LegacyVehicles;
        for (AActor* ExistingActor : ExistingVehiclePawns)
        {
            ALongWayVehiclePawn* ExistingVehicle = Cast<ALongWayVehiclePawn>(ExistingActor);
            if (ExistingVehicle)
            {
                LegacyVehicles.Add(ExistingVehicle);
            }
        }
        for (ALongWayVehiclePawn* LegacyVehicle : LegacyVehicles)
        {
            if (IsValid(LegacyVehicle))
            {
                if (AController* Controller = LegacyVehicle->GetController())
                {
                    Controller->UnPossess();
                }
                LegacyVehicle->AutoPossessPlayer = EAutoReceiveInput::Disabled;
                LegacyVehicle->Destroy();
            }
        }
    }

    Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}
