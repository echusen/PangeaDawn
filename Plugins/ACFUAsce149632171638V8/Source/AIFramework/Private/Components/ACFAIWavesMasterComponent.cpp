// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Components/ACFAIWavesMasterComponent.h"
#include "ACFAITypes.h"
#include "Components/ACFGroupAIComponent.h"
#include "Groups/ACFAIGroupSpawner.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include <Engine/World.h>

// Sets default values for this component's properties
UACFAIWavesMasterComponent::UACFAIWavesMasterComponent()
{
    // Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
    // off to improve performance if you don't need them.
    PrimaryComponentTick.bCanEverTick = false;

    // ...
}

// Called when the game starts
void UACFAIWavesMasterComponent::BeginPlay()
{
    Super::BeginPlay();

    // ...
}

void UACFAIWavesMasterComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UACFAIWavesMasterComponent, currentWaveIndex);
    DOREPLIFETIME(UACFAIWavesMasterComponent, bAreWavesStarted);
    DOREPLIFETIME(UACFAIWavesMasterComponent, bIsWaitingForNextWave);
}

void UACFAIWavesMasterComponent::StartWave()
{
    if (Internal_StartWave(0)) {
        bAreWavesStarted = true;
    }
}

void UACFAIWavesMasterComponent::OnComponentLoaded_Implementation()
{
    if (!bAreWavesStarted || !Waves.IsValidIndex(currentWaveIndex)) {
        return;
    }

    /*A wave that was already cleared has no agents left to wait for: binding to its group here would
    make the next wave on that same spawner end twice*/
    if (bIsWaitingForNextWave) {
        return;
    }

    /*The agents of the current wave come back from the save, the binding to their group does not:
    without it the loaded wave would never end*/
    if (Waves[currentWaveIndex].GroupSpawner) {
        UACFGroupAIComponent* groupComp = Waves[currentWaveIndex].GroupSpawner->GetAIGroupComponent();
        if (groupComp) {
            groupComp->OnAllAgentDeath.AddUniqueDynamic(this, &UACFAIWavesMasterComponent::HandleWaveFinished);
        }
    }
}

void UACFAIWavesMasterComponent::SetAutoProceedToNextWave(bool bInAutoProceedToNextWave)
{
    bAutoProceedToNextWave = bInAutoProceedToNextWave;
}

bool UACFAIWavesMasterComponent::Internal_StartWave(int32 waveIndex)
{
    if (Waves.IsValidIndex(waveIndex)) {
        if (Waves[waveIndex].GroupSpawner) {
            UACFGroupAIComponent* groupComp = Waves[waveIndex].GroupSpawner->GetAIGroupComponent();
            if (!Waves[waveIndex].WaveAgentsOverride.IsEmpty()) {
                /*An empty override keeps the agents placed on the spawner: those are the ones placeable in the editor*/
                groupComp->ReplaceAIToSpawn(Waves[waveIndex].WaveAgentsOverride);
            }
            groupComp->SetCanSpawnMultitpleTimes(true);
            groupComp->SpawnGroup();
            groupComp->OnAllAgentDeath.AddUniqueDynamic(this, &UACFAIWavesMasterComponent::HandleWaveFinished);
            bIsWaitingForNextWave = false;
            OnWaveStarted.Broadcast(waveIndex);
            return true;
        }
    }
    return false;
}

void UACFAIWavesMasterComponent::HandleWaveFinished()
{
    TerminateCurrentWave();

    if (!bAutoProceedToNextWave) {
        /*The cleared wave stops here: whatever paces the waves in this game starts the next one*/
        bIsWaitingForNextWave = true;
        return;
    }

    if (Waves.IsValidIndex(currentWaveIndex) && Waves[currentWaveIndex].secondsDelayToNextWave > 0.f) {
        FTimerDelegate nextWaveDelegate;
        nextWaveDelegate.BindUObject(this, &UACFAIWavesMasterComponent::ProceedToNextWave);

        GetWorld()->GetTimerManager().SetTimer(nextWaveHandle, nextWaveDelegate,
            Waves[currentWaveIndex].secondsDelayToNextWave, false);
    } else {
        ProceedToNextWave();
    }
}

void UACFAIWavesMasterComponent::TerminateCurrentWave()
{
    if (Waves.IsValidIndex(currentWaveIndex)) {
        if (Waves[currentWaveIndex].GroupSpawner) {
            UACFGroupAIComponent* groupComp = Waves[currentWaveIndex].GroupSpawner->GetAIGroupComponent();
            groupComp->OnAllAgentDeath.RemoveDynamic(this, &UACFAIWavesMasterComponent::HandleWaveFinished);
            OnWaveEnded.Broadcast(currentWaveIndex);
        }
    }
}

void UACFAIWavesMasterComponent::AddAgentToWave_Implementation(int32 waveIndex, TSubclassOf<AACFCharacter> agentClass, int32 count)
{
    if (Waves.IsValidIndex(waveIndex)) {
        Waves[waveIndex].AddAIToSpawn(agentClass, count);
    }
}

void UACFAIWavesMasterComponent::RemoveAgentFromWave_Implementation(int32 waveIndex, TSubclassOf<AACFCharacter> agentClass, int32 count)
{
    if (Waves.IsValidIndex(waveIndex)) {
        Waves[waveIndex].RemoveAIToSpawn(agentClass, count);
    }
}

void UACFAIWavesMasterComponent::ProceedToNextWave_Implementation()
{
    if (!bAreWavesStarted) {
        UE_LOG(LogTemp, Warning, TEXT("%s has no running wave to proceed from, start the waves first. - UACFAIWavesMasterComponent::ProceedToNextWave"),
            *GetNameSafe(GetOwner()));
        return;
    }

    bIsWaitingForNextWave = false;
    currentWaveIndex++;

    /*Running out of waves is the one and only reason the waves are over*/
    if (!Waves.IsValidIndex(currentWaveIndex)) {
        OnAllWavesEnded.Broadcast();
        currentWaveIndex = 0;
        bAreWavesStarted = false;
        return;
    }

    if (!Internal_StartWave(currentWaveIndex)) {
        /*A wave that exists but cannot be spawned is a broken configuration, not the end of the
        waves: ending them all here would hand whatever is waiting on OnAllWavesEnded a completion it
        never earned. The cleared wave keeps waiting instead, so the next call tries this one again*/
        UE_LOG(LogTemp, Error, TEXT("%s could not start wave %i, check its Group Spawner and its agents. The cleared wave keeps waiting. - UACFAIWavesMasterComponent::ProceedToNextWave"),
            *GetNameSafe(GetOwner()), currentWaveIndex);
        currentWaveIndex--;
        bIsWaitingForNextWave = true;
        return;
    }

    OnWaveProgressed.Broadcast(currentWaveIndex);
}

bool UACFAIWavesMasterComponent::SetWaves(const TArray<FWaveConfig>& inWaves)
{
    if (bAreWavesStarted) {
        UE_LOG(LogTemp, Warning, TEXT("Waves are already running, they can't be replaced. - UACFAIWavesMasterComponent::SetWaves"));
        return false;
    }

    Waves = inWaves;
    currentWaveIndex = 0;
    bIsWaitingForNextWave = false;
    return true;
}

bool UACFAIWavesMasterComponent::RestoreWavesAfterLoad(const TArray<FWaveConfig>& inWaves)
{
    if (!inWaves.IsValidIndex(currentWaveIndex)) {
        UE_LOG(LogTemp, Error, TEXT("%s was loaded on wave %i, which the %i provided waves do not hold: the waves are left as they are. - UACFAIWavesMasterComponent::RestoreWavesAfterLoad"),
            *GetNameSafe(GetOwner()), currentWaveIndex, inWaves.Num());
        return false;
    }

    /*The progress is the only runtime state here, and it is the one the save game brought back:
    the waves come from the game's own data and are the only thing replaced*/
    Waves = inWaves;
    return true;
}

bool UACFAIWavesMasterComponent::TryGetWaveConfigAtIndex(int32 waveIndex, FWaveConfig& outWaveConfig)
{
    if (Waves.IsValidIndex(waveIndex)) {
        outWaveConfig = Waves[waveIndex];
        return true;
    }
    return false;
}
