// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Groups/ACFArenaMaster.h"
#include "Components/ACFAIWavesMasterComponent.h"
#include "Components/ACFCurrencyComponent.h"
#include "Components/ACFInventoryComponent.h"
#include <Engine/DataTable.h>

// Sets default values
AACFArenaMaster::AACFArenaMaster()
{
    PrimaryActorTick.bCanEverTick = false;
    ArenaEventsTable = nullptr;

    wavesComp = CreateDefaultSubobject<UACFAIWavesMasterComponent>(TEXT("Waves Master"));

    /*Arena events are paced from the outside: a cleared event waits instead of chaining*/
    wavesComp->SetAutoProceedToNextWave(false);
}

void AACFArenaMaster::StartArenaSequence_Implementation()
{
    StartArena();
}

bool AACFArenaMaster::StartArena()
{
    if (!HasAuthority()) {
        UE_LOG(LogTemp, Warning, TEXT("Arenas can only be started server side. - AACFArenaMaster::StartArena"));
        return false;
    }

    UACFAIWavesMasterComponent* wavesComponent = GetWavesComponent();
    if (!wavesComponent) {
        return false;
    }

    if (wavesComponent->AreWavesStarted()) {
        UE_LOG(LogTemp, Warning, TEXT("Arena %s is already running. - AACFArenaMaster::StartArena"), *GetName());
        return false;
    }

    if (!ReadArenaEvents()) {
        return false;
    }

    if (!wavesComponent->SetWaves(BuildArenaWaves())) {
        return false;
    }

    /*The first event is started by StartWave, so the bindings need to be in place before it*/
    wavesComponent->OnWaveStarted.AddUniqueDynamic(this, &AACFArenaMaster::HandleArenaEventStarted);
    wavesComponent->OnWaveEnded.AddUniqueDynamic(this, &AACFArenaMaster::HandleArenaEventCleared);
    wavesComponent->OnAllWavesEnded.AddUniqueDynamic(this, &AACFArenaMaster::HandleAllEventsEnded);

    wavesComponent->StartWave();

    if (!wavesComponent->AreWavesStarted()) {
        wavesComponent->OnWaveStarted.RemoveDynamic(this, &AACFArenaMaster::HandleArenaEventStarted);
        wavesComponent->OnWaveEnded.RemoveDynamic(this, &AACFArenaMaster::HandleArenaEventCleared);
        wavesComponent->OnAllWavesEnded.RemoveDynamic(this, &AACFArenaMaster::HandleAllEventsEnded);
        UE_LOG(LogTemp, Error, TEXT("Arena %s could not start its first event, check the first row of %s. - AACFArenaMaster::StartArena"),
            *GetName(), *GetNameSafe(ArenaEventsTable));
        return false;
    }

    OnArenaStarted.Broadcast();
    return true;
}

void AACFArenaMaster::StartNextArenaEventSequence_Implementation()
{
    StartNextArenaEvent();
}

bool AACFArenaMaster::StartNextArenaEvent()
{
    if (!HasAuthority()) {
        UE_LOG(LogTemp, Warning, TEXT("Arenas can only be advanced server side. - AACFArenaMaster::StartNextArenaEvent"));
        return false;
    }

    UACFAIWavesMasterComponent* wavesComponent = GetWavesComponent();
    if (!wavesComponent || !wavesComponent->IsWaitingForNextWave()) {
        UE_LOG(LogTemp, Warning, TEXT("Arena %s has no cleared event waiting to be followed. - AACFArenaMaster::StartNextArenaEvent"), *GetName());
        return false;
    }

    /*The waves component completes the arena by itself when the cleared event was the last one*/
    wavesComponent->ProceedToNextWave();
    return true;
}

bool AACFArenaMaster::IsWaitingForNextArenaEvent() const
{
    const UACFAIWavesMasterComponent* wavesComponent = GetWavesComponent();
    return wavesComponent && wavesComponent->IsWaitingForNextWave();
}

void AACFArenaMaster::CompleteArenaSequence_Implementation()
{
}

bool AACFArenaMaster::IsArenaStarted() const
{
    const UACFAIWavesMasterComponent* wavesComponent = GetWavesComponent();
    return wavesComponent && wavesComponent->AreWavesStarted();
}

int32 AACFArenaMaster::GetCurrentArenaEventIndex() const
{
    const UACFAIWavesMasterComponent* wavesComponent = GetWavesComponent();
    return wavesComponent ? wavesComponent->GetCurrentWaveIndex() : INDEX_NONE;
}

bool AACFArenaMaster::TryGetArenaEventAtIndex(int32 eventIndex, FACFArenaEvent& outArenaEvent)
{
    if (ArenaEvents.IsValidIndex(eventIndex)) {
        outArenaEvent = ArenaEvents[eventIndex];
        return true;
    }
    return false;
}

bool AACFArenaMaster::GrantArenaEventRewards(const int32 eventIndex, APawn* playerPawn)
{
    if (!HasAuthority()) {
        UE_LOG(LogTemp, Warning, TEXT("Arena rewards can only be granted server side. - AACFArenaMaster::GrantArenaEventRewards"));
        return false;
    }

    if (!playerPawn || !ArenaEvents.IsValidIndex(eventIndex)) {
        return false;
    }

    const FACFArenaEvent& arenaEvent = ArenaEvents[eventIndex];
    bool bSomethingGranted = false;

    if (!arenaEvent.RewardItems.IsEmpty()) {
        UACFInventoryComponent* inventoryComp = playerPawn->FindComponentByClass<UACFInventoryComponent>();
        if (inventoryComp) {
            for (const FBaseItem& rewardItem : arenaEvent.RewardItems) {
                if (rewardItem.ItemClass) {
                    /*Arena rewards go in the bag, the player decides what to wear*/
                    inventoryComp->AddItemToInventory(rewardItem, false);
                    bSomethingGranted = true;
                }
            }
        } else {
            UE_LOG(LogTemp, Warning, TEXT("%s has no Inventory Component: the reward items of arena %s are lost. - AACFArenaMaster::GrantArenaEventRewards"),
                *playerPawn->GetName(), *GetName());
        }
    }

    if (arenaEvent.RewardCurrency > 0.f) {
        UACFCurrencyComponent* currencyComp = playerPawn->FindComponentByClass<UACFCurrencyComponent>();
        if (currencyComp) {
            currencyComp->AddCurrency(arenaEvent.RewardCurrency);
            bSomethingGranted = true;
        } else {
            UE_LOG(LogTemp, Warning, TEXT("%s has no Currency Component: the reward coins of arena %s are lost. - AACFArenaMaster::GrantArenaEventRewards"),
                *playerPawn->GetName(), *GetName());
        }
    }

    return bSomethingGranted;
}

void AACFArenaMaster::ResumeArenaAfterLoad()
{
    if (!HasAuthority() || !IsArenaStarted()) {
        return;
    }

    /*A save game brings back the event the arena was interrupted on, never the events themselves:
    a wave holds a spawner and the agent classes to spawn, which a save game cannot carry. They are
    read from the table again and put back, or the arena would resume on empty events*/
    if (!ReadArenaEvents()) {
        return;
    }

    UACFAIWavesMasterComponent* wavesComponent = GetWavesComponent();
    if (!wavesComponent || !wavesComponent->RestoreWavesAfterLoad(BuildArenaWaves())) {
        UE_LOG(LogTemp, Error, TEXT("Arena %s could not be resumed on the event it was saved on, check %s. - AACFArenaMaster::ResumeArenaAfterLoad"),
            *GetName(), *GetNameSafe(ArenaEventsTable));
        return;
    }

    /*Delegates are not serialized: without them the resumed arena would never progress nor complete*/
    wavesComponent->OnWaveStarted.AddUniqueDynamic(this, &AACFArenaMaster::HandleArenaEventStarted);
    wavesComponent->OnWaveEnded.AddUniqueDynamic(this, &AACFArenaMaster::HandleArenaEventCleared);
    wavesComponent->OnAllWavesEnded.AddUniqueDynamic(this, &AACFArenaMaster::HandleAllEventsEnded);
}

void AACFArenaMaster::HandleArenaEventStarted(const int32 waveIndex)
{
    OnArenaEventStarted.Broadcast(waveIndex);
}

void AACFArenaMaster::HandleArenaEventCleared(const int32 waveIndex)
{
    OnArenaEventCleared.Broadcast(waveIndex);
}

void AACFArenaMaster::HandleAllEventsEnded()
{
    UACFAIWavesMasterComponent* wavesComponent = GetWavesComponent();
    if (wavesComponent) {
        wavesComponent->OnWaveStarted.RemoveDynamic(this, &AACFArenaMaster::HandleArenaEventStarted);
        wavesComponent->OnWaveEnded.RemoveDynamic(this, &AACFArenaMaster::HandleArenaEventCleared);
        wavesComponent->OnAllWavesEnded.RemoveDynamic(this, &AACFArenaMaster::HandleAllEventsEnded);
    }

    OnArenaCompleted.Broadcast();
    CompleteArenaSequence();
}

TArray<FWaveConfig> AACFArenaMaster::BuildArenaWaves() const
{
    TArray<FWaveConfig> arenaWaves;
    arenaWaves.Reserve(ArenaEvents.Num());
    for (const FACFArenaEvent& arenaEvent : ArenaEvents) {
        arenaWaves.Add(arenaEvent.WaveConfig);
    }
    return arenaWaves;
}

bool AACFArenaMaster::ReadArenaEvents()
{
    ArenaEvents.Empty();

    if (!ArenaEventsTable) {
        UE_LOG(LogTemp, Error, TEXT("Arena %s has no Arena Events Table. - AACFArenaMaster::ReadArenaEvents"), *GetName());
        return false;
    }

    /*Events are played in the same order the Data Table lists its rows*/
    for (const FName& rowName : ArenaEventsTable->GetRowNames()) {
        const FACFArenaEvent* arenaEvent = ArenaEventsTable->FindRow<FACFArenaEvent>(rowName, TEXT("ACFArenaMaster"));
        if (!arenaEvent) {
            continue;
        }

        FACFArenaEvent eventToPlay = *arenaEvent;

        if (eventToPlay.WaveConfig.GroupSpawner.IsNull()) {
            /*The arena spawns its own events: a row names a spawner only to be spawned elsewhere*/
            eventToPlay.WaveConfig.GroupSpawner = this;
        } else if (!eventToPlay.WaveConfig.GroupSpawner.IsValid() && !eventToPlay.WaveConfig.GroupSpawner.LoadSynchronous()) {
            /*Group spawners live in the level: make sure the reference is resolved before the event is played*/
            UE_LOG(LogTemp, Warning, TEXT("Arena event %s refers to a Group Spawner that is not loaded: %s. - AACFArenaMaster::ReadArenaEvents"),
                *rowName.ToString(), *eventToPlay.WaveConfig.GroupSpawner.ToSoftObjectPath().ToString());
        }

        ArenaEvents.Add(eventToPlay);
    }

    if (ArenaEvents.IsEmpty()) {
        UE_LOG(LogTemp, Error, TEXT("Arena %s has no usable event in %s. - AACFArenaMaster::ReadArenaEvents"),
            *GetName(), *GetNameSafe(ArenaEventsTable));
        return false;
    }

    return true;
}
