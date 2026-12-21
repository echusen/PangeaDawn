// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AGSAction.h"
#include "CoreMinimal.h"

#include "ACFStartNextArenaEventAction.generated.h"

class AACFArenaMaster;

/** Starts the arena, or the event that follows the cleared one, through the arena's own sequence. */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, HideCategories = ("DoNotShow"), CollapseCategories,
    meta = (DisplayName = "ACF StartNextArenaEvent", Keywords = "Arena Waves Event Quest Dialogue"))
class ASCENTGRAPHINTEGRATIONS_API UACFStartNextArenaEventAction : public UAGSAction {
    GENERATED_BODY()

public:
    /** Triggers the entry sequence on an arena that never started, the sequence of the next event on
     * one waiting to be advanced. Success means the sequence was started, not that the enemies are
     * already spawned: the arena Blueprint may travel or fade first. */
    UFUNCTION(BlueprintCallable, Category = "ACF", meta = (DisplayName = "Start Next Arena Event", ToolTip = "Triggers the arena entry sequence when the arena never started, the sequence of the next event when an event has been cleared, on authority. Returns false when the arena is unloaded or while an event is still being fought."))
    bool StartNextArenaEvent();

protected:
    virtual void ExecuteAction_Implementation(APlayerController* playerController, UAGSGraphNode* nodeOwner) override;

    /** Loaded arena to advance. Leave it empty to use the actor that owns this graph, which covers
     * the common case of a dialogue sitting on the arena master itself. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TSoftObjectPtr<AACFArenaMaster> ArenaMaster;
};
