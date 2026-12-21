// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "ACFAITypes.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

#include "ACFAIWavesMasterComponent.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaveStarted, const int32, waveIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaveEnded, const int32, waveIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAllWavesEnded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaveProgressed, const int32, newIndex);


UCLASS(ClassGroup = (ACF), meta = (BlueprintSpawnableComponent))
class AIFRAMEWORK_API UACFAIWavesMasterComponent : public UActorComponent {
    GENERATED_BODY()

public:
    // Sets default values for this component's properties
    UACFAIWavesMasterComponent();

protected:
    // Called when the game starts
    virtual void BeginPlay() override;

	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /*The waves to be played, in order. These are authored data, not runtime state: a save game
    carries the wave this component was interrupted on, never the waves themselves, since a wave
    holds a spawner and the agent classes to spawn and a save game cannot bring those back.
    The waves placed here in the editor are still in place after a load; a game that fills them at
    runtime with SetWaves puts them back with RestoreWavesAfterLoad once it is loaded*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    TArray<FWaveConfig> Waves;

    /*Starts the next wave by itself once the current one is cleared, after its configured delay.
    Turn it off to have the game pace the waves and start each one with ProceedToNextWave*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    bool bAutoProceedToNextWave = true;

public:
    /*Starts the waves from the first index*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintCallable, Category = ACF)
    void StartWave();

    /*Called by the save system once this component has been loaded: the current wave is saved,
    the binding to its group is not, so it is restored here*/
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = ACF)
    void OnComponentLoaded();
    virtual void OnComponentLoaded_Implementation();

    /*Adds an agent of the provided type to the provided wave index*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(Server, Reliable, BlueprintCallable, Category = ACF)
    void AddAgentToWave(int32 waveIndex, TSubclassOf<AACFCharacter> agentClass, int32 count = 1);

    /*Removes an agent of the provided type to the provided wave index*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(Server, Reliable, BlueprintCallable, Category = ACF)
    void RemoveAgentFromWave(int32 waveIndex, TSubclassOf<AACFCharacter> agentClass, int32 count = 1);

    /*Procedes to the wave at the next index. Is automatically called when a waves end*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(Server, Reliable, BlueprintCallable, Category = ACF)
    void ProceedToNextWave();

    UFUNCTION(BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Set Auto Proceed To Next Wave", ToolTip = "Turn it off to pace the waves from the outside: each cleared wave then waits for a Proceed To Next Wave call instead of chaining by itself."))
    void SetAutoProceedToNextWave(bool bInAutoProceedToNextWave);

    UFUNCTION(BlueprintPure, Category = ACF,
        meta = (DisplayName = "Is Auto Proceeding To Next Wave", ToolTip = "True while the waves chain by themselves, each one after its configured delay."))
    bool IsAutoProceedingToNextWave() const
    {
        return bAutoProceedToNextWave;
    }

    /*True once a wave has been cleared and the next one is waiting to be started from the outside*/
    UFUNCTION(BlueprintPure, Category = ACF,
        meta = (DisplayName = "Is Waiting For Next Wave", ToolTip = "True once a wave has been cleared and the next one waits to be started from the outside. Always false while auto proceed is on."))
    bool IsWaitingForNextWave() const
    {
        return bIsWaitingForNextWave;
    }

    UFUNCTION(BlueprintPure, Category = ACF)
    int32 GetCurrentWaveIndex() const
    {
        return currentWaveIndex;
    }

    UFUNCTION(BlueprintCallable, Category = ACF)
    bool TryGetWaveConfigAtIndex(int32 waveIndex, FWaveConfig& outWaveConfig);

    /*Replaces the configured waves, to drive them from external data like a Data Table.
    Refused while the waves are running*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintCallable, Category = ACF)
    bool SetWaves(const TArray<FWaveConfig>& inWaves);

    /*Puts the waves back into a component that a save game has just restored, for a game that fills
    them at runtime with SetWaves. The wave the component was interrupted on, and whether it is
    waiting for the next one, are left exactly as the save game had them*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Restore Waves After Load", ToolTip = "Puts the waves back into a component restored by a save game, without touching its progress: the wave it was interrupted on and whether it waits for the next one are left as the save game had them. Returns false when the provided waves do not hold the wave it was interrupted on."))
    bool RestoreWavesAfterLoad(const TArray<FWaveConfig>& inWaves);

    UFUNCTION(BlueprintPure, Category = ACF)
    TArray<FWaveConfig> GetWaves() const
    {
        return Waves;
    }

    UFUNCTION(BlueprintPure, Category = ACF)
    int32 GetWavesNum() const
    {
        return Waves.Num();
    }

    UFUNCTION(BlueprintPure, Category = ACF)
    bool AreWavesStarted() const
    {
        return bAreWavesStarted;
    }

    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnWaveStarted OnWaveStarted;

    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnWaveEnded OnWaveEnded;

    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnAllWavesEnded OnAllWavesEnded;

    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnWaveProgressed OnWaveProgressed;

private:
    /*Saved with the owner, so a loaded game resumes from the wave it was interrupted on*/
    UPROPERTY(Replicated, SaveGame)
    int32 currentWaveIndex;

    UPROPERTY(Replicated, SaveGame)
    bool bAreWavesStarted = false;

    /*Saved with the owner too: a game saved between two waves still waits for the next one*/
    UPROPERTY(Replicated, SaveGame)
    bool bIsWaitingForNextWave = false;

    bool Internal_StartWave(int32 waveIndex);

    UFUNCTION()
    void HandleWaveFinished();

    void TerminateCurrentWave();

    FTimerHandle nextWaveHandle;
};
