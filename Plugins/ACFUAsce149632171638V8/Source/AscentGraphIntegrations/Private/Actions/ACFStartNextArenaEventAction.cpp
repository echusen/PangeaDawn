// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Actions/ACFStartNextArenaEventAction.h"

#include "Groups/ACFArenaMaster.h"
#include "Logging.h"

void UACFStartNextArenaEventAction::ExecuteAction_Implementation(APlayerController* playerController, UAGSGraphNode* nodeOwner)
{
    Super::ExecuteAction_Implementation(playerController, nodeOwner);
    StartNextArenaEvent();
}

bool UACFStartNextArenaEventAction::StartNextArenaEvent()
{
    AACFArenaMaster* arena = ArenaMaster.Get();
    if (!IsValid(arena)) {
        arena = Cast<AACFArenaMaster>(GetGraphOwnerActor());
    }

    if (!IsValid(arena)) {
        UE_LOG(ACFLog, Warning, TEXT("ACF StartNextArenaEvent: no loaded Arena Master. Arena=%s GraphOwner=%s"),
            *ArenaMaster.ToSoftObjectPath().ToString(), *GetNameSafe(GetGraphOwnerActor()));
        return false;
    }

    if (!arena->HasAuthority()) {
        UE_LOG(ACFLog, Warning, TEXT("ACF StartNextArenaEvent: arenas can only be advanced server side."));
        return false;
    }

    /*An arena that never started has no cleared event to follow: this is the first fight, so the
    entry sequence is the one to play*/
    if (!arena->IsArenaStarted()) {
        arena->StartArenaSequence();
        return true;
    }

    /*Checked before the sequence, so a graph played again does not travel the player for nothing*/
    if (!arena->IsWaitingForNextArenaEvent()) {
        UE_LOG(ACFLog, Warning, TEXT("ACF StartNextArenaEvent: %s has no cleared event waiting to be followed."),
            *arena->GetName());
        return false;
    }

    arena->StartNextArenaEventSequence();
    return true;
}
