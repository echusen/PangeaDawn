// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "ACFAITypes.h"
#include "CoreMinimal.h"
#include "Groups/ACFAIGroupSpawner.h"

#include "ACFArenaMaster.generated.h"

class UACFAIWavesMasterComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnArenaStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnArenaCompleted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnArenaEventStarted, const int32, eventIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnArenaEventCleared, const int32, eventIndex);

/**
 * A Group Spawner that takes its waves from a Data Table of FACFArenaEvent, one row per arena event,
 * played in row order. The arena spawns its own events: the agents of every row are spawned by this
 * actor, at the offsets of the row, so the arena is one actor in the level and the same events table
 * can be reused by another arena somewhere else. A row only fills its Group Spawner to have that
 * event spawned by a different spawner than the arena itself.
 * Every event stops once it is cleared and OnArenaEventCleared is broadcasted:
 * the arena does not know what starts the next one, it only exposes StartNextArenaEventSequence for
 * whatever paces it in this game (a dialogue, an interactable, a timer). The call after the last
 * event broadcasts OnArenaCompleted: that is the event a quest objective binds to.
 * Blueprint children override StartArenaSequence / StartNextArenaEventSequence /
 * CompleteArenaSequence to add their own flow (teleports, fades, delays).
 * The event the arena is on lives in the waves component, which is marked to be serialized: a game
 * that saves that component resumes the arena by calling ResumeArenaAfterLoad, which reads the events
 * from the table again since a save game carries the event the arena was on but not the events.
 */
UCLASS(BlueprintType, Blueprintable)
class AIFRAMEWORK_API AACFArenaMaster : public AACFAIGroupSpawner {
    GENERATED_BODY()

public:
    // Sets default values for this actor's properties
    AACFArenaMaster();

    /*The component that holds the events of this arena and the one it is on*/
    UFUNCTION(BlueprintPure, Category = ACF,
        meta = (DisplayName = "Get Waves Component", ToolTip = "The component that plays the arena events, one wave per event, in the row order of the events Data Table."))
    UACFAIWavesMasterComponent* GetWavesComponent() const
    {
        return wavesComp;
    }

    /*The entry point of the arena, to be called by a quest objective or an interactable.
    The default implementation starts the arena right away, Blueprint children override it to bring
    the player in first and call StartArena at the end of their sequence*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Start Arena Sequence", ToolTip = "Entry point of the arena, to be called server side. The default implementation starts the arena right away: override it to bring the player in first and call Start Arena at the end of the sequence."))
    void StartArenaSequence();
    virtual void StartArenaSequence_Implementation();

    /*Fills the waves with the events of ArenaEventsTable and starts the first one*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Start Arena", ToolTip = "Reads the arena events from the Data Table and starts the first one. Returns false off authority, when the arena is already running or when the table holds no event."))
    bool StartArena();

    /*The entry point of every event after the first, to be called by whatever paces this arena.
    The default implementation starts the next event right away, Blueprint children override it to
    play their own sequence and call StartNextArenaEvent at the end of it*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Start Next Arena Event Sequence", ToolTip = "Entry point of every event after the first, to be called server side by whatever paces this arena. The default implementation starts the next event right away: override it to play a sequence and call Start Next Arena Event at the end of it."))
    void StartNextArenaEventSequence();
    virtual void StartNextArenaEventSequence_Implementation();

    /*Starts the event that follows the cleared one, or completes the arena when the cleared one was
    the last. Refused while an event is still being fought*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Start Next Arena Event", ToolTip = "Starts the event that follows the cleared one, or completes the arena when the cleared one was the last. Returns false off authority or while an event is still being fought."))
    bool StartNextArenaEvent();

    /*True while an event has been cleared and the arena waits to be told to start the next one*/
    UFUNCTION(BlueprintPure, Category = ACF,
        meta = (DisplayName = "Is Waiting For Next Arena Event", ToolTip = "True while an event has been cleared and the arena waits to be told to start the next one. Use it as a condition on whatever paces the arena."))
    bool IsWaitingForNextArenaEvent() const;

    /*Called once all the arena events are cleared, after OnArenaCompleted is broadcasted.
    The default implementation does nothing, Blueprint children override it to bring the player back*/
    UFUNCTION(BlueprintNativeEvent, Category = ACF,
        meta = (DisplayName = "Complete Arena Sequence", ToolTip = "Called once every arena event is cleared, right after On Arena Completed is broadcasted. The default implementation does nothing: override it to bring the player back."))
    void CompleteArenaSequence();
    virtual void CompleteArenaSequence_Implementation();

    UFUNCTION(BlueprintPure, Category = ACF,
        meta = (DisplayName = "Is Arena Started", ToolTip = "True from the moment the first event starts until the arena is completed, loaded games included."))
    bool IsArenaStarted() const;

    /*Rebuilds what a save game cannot carry: the events read from the table and the bindings to the
    waves component. To be called by whatever restores this actor once its components are loaded*/
    UFUNCTION(BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Resume Arena After Load", ToolTip = "Rebinds a loaded arena to its waves and reads its events again, so an arena saved mid fight keeps progressing and completing. Does nothing off authority or on an arena that was not started."))
    void ResumeArenaAfterLoad();

    UFUNCTION(BlueprintPure, Category = ACF,
        meta = (DisplayName = "Get Current Arena Event Index", ToolTip = "Zero based index of the event the arena is on, in the row order of the events Data Table."))
    int32 GetCurrentArenaEventIndex() const;

    UFUNCTION(BlueprintPure, Category = ACF,
        meta = (DisplayName = "Get Arena Events Num", ToolTip = "How many events this arena holds. Zero until the arena is started, since the events are read from the Data Table at that moment."))
    int32 GetArenaEventsNum() const
    {
        return ArenaEvents.Num();
    }

    /*The events of this arena, in row order, as they were read from ArenaEventsTable*/
    UFUNCTION(BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Try Get Arena Event At Index", ToolTip = "Reads the arena event at the provided index, in the row order of the events Data Table. Returns false when the index is out of range."))
    bool TryGetArenaEventAtIndex(int32 eventIndex, FACFArenaEvent& outArenaEvent);

    /*Gives the items and the coins of an arena event to the player, to be called once that event is
    cleared*/
    /*NEEDS TO BE CALLED SERVER SIDE!*/
    UFUNCTION(BlueprintCallable, Category = ACF,
        meta = (DisplayName = "Grant Arena Event Rewards", ToolTip = "Gives the Reward Items and the Reward Currency of the provided arena event to the player pawn. Returns false off authority, on an index out of range or when nothing could be granted."))
    bool GrantArenaEventRewards(int32 eventIndex, class APawn* playerPawn);

    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnArenaStarted OnArenaStarted;

    /*Broadcasted once all the arena events are cleared*/
    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnArenaCompleted OnArenaCompleted;

    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnArenaEventStarted OnArenaEventStarted;

    /*Broadcasted when an event is cleared and the arena waits for the next one to be started*/
    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnArenaEventCleared OnArenaEventCleared;

protected:
    /*Plays the events of this arena as its waves*/
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = ACF)
    TObjectPtr<UACFAIWavesMasterComponent> wavesComp;

    /*Every row of this table is an event of this arena, played in row order*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF,
        meta = (RequiredAssetDataTags = "RowStructure=/Script/AIFramework.ACFArenaEvent"))
    TObjectPtr<UDataTable> ArenaEventsTable;

    /*Events read from ArenaEventsTable when the arena starts*/
    UPROPERTY(BlueprintReadOnly, Category = ACF)
    TArray<FACFArenaEvent> ArenaEvents;

private:
    UFUNCTION()
    void HandleArenaEventStarted(const int32 waveIndex);

    UFUNCTION()
    void HandleArenaEventCleared(const int32 waveIndex);

    UFUNCTION()
    void HandleAllEventsEnded();

    bool ReadArenaEvents();

    /*The events of this arena as the waves component takes them, one wave per event*/
    TArray<FWaveConfig> BuildArenaWaves() const;
};
