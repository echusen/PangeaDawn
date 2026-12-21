// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AQSQuestObjective.h"
#include "CoreMinimal.h"

#include "ACFArenaObjective.generated.h"

class AACFArenaMaster;

/** Objective advanced by an arena: every cleared arena event counts as one repetition, so the
 * objective's Repetitions decide how many events it asks for and the quest UI shows that progress.
 * It completes on the last repetition, or when the arena has no event left to clear.
 * It can also be the objective that brings the player to the arena in the first place. */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, HideCategories = ("DoNotShow"), CollapseCategories,
    meta = (DisplayName = "ACF Arena Objective", Keywords = "Arena Waves Event Quest"))
class ASCENTGRAPHINTEGRATIONS_API UACFArenaObjective : public UAQSQuestObjective {
    GENERATED_BODY()

public:
    /** The arena this objective waits for, either the configured one or the first arena among the
     * objective targets. */
    UFUNCTION(BlueprintPure, Category = "ACF", meta = (DisplayName = "Get Arena Master", ToolTip = "The arena this objective waits for: the configured one, or the first arena among the objective targets. None when the arena is not loaded."))
    AACFArenaMaster* GetArenaMaster() const;

protected:
    virtual void OnObjectiveStarted_Implementation() override;
    virtual void OnObjectiveCompleted_Implementation() override;
    virtual void OnObjectiveInterrupted_Implementation() override;

    /** The arena of this objective. Leave it empty to use the objective's referenced targets, which
     * only works when the arena actor also has an AQSQuestTargetComponent. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ACF")
    TSoftObjectPtr<AACFArenaMaster> ArenaMaster;

    /** Starts the arena sequence as soon as this objective starts, travel to the arena included.
     * Turn it off when something else in the level starts the arena. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ACF")
    bool bStartArenaOnObjectiveStarted = true;

private:
    UFUNCTION()
    void HandleArenaEventCleared(const int32 eventIndex);

    UFUNCTION()
    void HandleArenaCompleted();

    void UnbindFromArena();

    TWeakObjectPtr<AACFArenaMaster> boundArena;
};
