#include "TLWWorldSeed.h"

#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Net/UnrealNetwork.h"

void ATLWGameState::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (!HasAuthority() || !GetWorld()->IsGameWorld()) return;

    // Travel options can override the default launch seed on a per-map basis.
    FString Option = GetWorld()->URL.GetOption(TEXT("Seed="), TEXT(""));
    if (Option.IsEmpty())
    {
        FParse::Value(FCommandLine::Get(), TEXT("-TLWSeed="), Option);
    }
    int64 Requested = 0;
    if (Option.IsNumeric() && LexTryParseString(Requested, *Option) && Requested > 0 && Requested <= MAX_int32)
    {
        WorldSeed = static_cast<int32>(Requested);
    }
    else
    {
        WorldSeed = 1 + static_cast<int32>(FGuid::NewGuid().A % MAX_int32);
    }
    UE_LOG(LogTemp, Display, TEXT("The Long Way world seed %d (replay with -TLWSeed=%d)"), WorldSeed, WorldSeed);
}

void ATLWGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ATLWGameState, WorldSeed, COND_InitialOnly);
}

int32 TLWWorldSeed::Get(const UWorld* World)
{
    const ATLWGameState* State = World ? World->GetGameState<ATLWGameState>() : nullptr;
    return State ? State->GetWorldSeed() : 0;
}
