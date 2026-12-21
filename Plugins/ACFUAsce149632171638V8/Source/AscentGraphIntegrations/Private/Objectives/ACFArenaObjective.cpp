// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Objectives/ACFArenaObjective.h"

#include "GameFramework/Actor.h"
#include "Groups/ACFArenaMaster.h"
#include "Logging.h"

AACFArenaMaster* UACFArenaObjective::GetArenaMaster() const
{
    if (AACFArenaMaster* arena = ArenaMaster.Get()) {
        return arena;
    }

    for (AActor* target : GetObjectiveTargetsActors()) {
        if (AACFArenaMaster* arena = Cast<AACFArenaMaster>(target)) {
            return arena;
        }
    }

    return nullptr;
}

void UACFArenaObjective::OnObjectiveStarted_Implementation()
{
    Super::OnObjectiveStarted_Implementation();

    AACFArenaMaster* arena = GetArenaMaster();
    if (!IsValid(arena)) {
        UE_LOG(ACFLog, Error, TEXT("ACF Arena Objective '%s' has no loaded Arena Master: nothing will complete it. Arena=%s"),
            *GetObjectiveTag().ToString(), *ArenaMaster.ToSoftObjectPath().ToString());
        return;
    }

    arena->OnArenaEventCleared.AddUniqueDynamic(this, &UACFArenaObjective::HandleArenaEventCleared);
    arena->OnArenaCompleted.AddUniqueDynamic(this, &UACFArenaObjective::HandleArenaCompleted);
    boundArena = arena;

    /*A loaded game restarts the objectives that were in progress: an arena that is already running
    keeps going from the event it was saved on instead of travelling back to the first one*/
    if (bStartArenaOnObjectiveStarted && !arena->IsArenaStarted()) {
        arena->StartArenaSequence();
    }
}

void UACFArenaObjective::OnObjectiveCompleted_Implementation()
{
    UnbindFromArena();
    Super::OnObjectiveCompleted_Implementation();
}

void UACFArenaObjective::OnObjectiveInterrupted_Implementation()
{
    UnbindFromArena();
    Super::OnObjectiveInterrupted_Implementation();
}

void UACFArenaObjective::HandleArenaEventCleared(const int32 eventIndex)
{
    /*One repetition per cleared event: the objective completes on its last repetition and the quest
    UI is updated at every one of them, so the player reads how many events are left*/
    CompleteObjective();
}

void UACFArenaObjective::HandleArenaCompleted()
{
    UnbindFromArena();

    /*The arena has no event left to clear, so an objective asking for more repetitions than the
    arena holds events cannot stall the quest: whatever is missing is granted here*/
    int32 repetitionsLeft = FMath::Max(1, GetRepetitions() - GetCurrentRepetitions());
    while (repetitionsLeft > 0) {
        CompleteObjective();
        repetitionsLeft--;
    }
}

void UACFArenaObjective::UnbindFromArena()
{
    if (AACFArenaMaster* arena = boundArena.Get()) {
        arena->OnArenaEventCleared.RemoveDynamic(this, &UACFArenaObjective::HandleArenaEventCleared);
        arena->OnArenaCompleted.RemoveDynamic(this, &UACFArenaObjective::HandleArenaCompleted);
    }
    boundArena.Reset();
}
