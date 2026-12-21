// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Actions/ACFStartWorldDialogueAction.h"

#include "ADSDialogueSubsystem.h"
#include "Engine/Engine.h"
#include "Graph/ADSWorldDialogue.h"
#include "Logging.h"

void UACFStartWorldDialogueAction::ExecuteAction_Implementation(APlayerController* playerController, UAGSGraphNode* nodeOwner)
{
    Super::ExecuteAction_Implementation(playerController, nodeOwner);
    StartWorldDialogue();
}

bool UACFStartWorldDialogueAction::StartWorldDialogue()
{
    AActor* ownerActor = GetGraphOwnerActor();
    if (!IsValid(ownerActor)) {
        UE_LOG(ACFLog, Warning, TEXT("ACF Start World Dialogue: this graph has no owning actor to speak the dialogue."));
        return false;
    }

    UADSWorldDialogue* dialogue = GetOrCreateDialogueInstance(ownerActor);
    if (!IsValid(dialogue)) {
        UE_LOG(ACFLog, Warning, TEXT("ACF Start World Dialogue: %s is not a loadable world dialogue."),
            *WorldDialogue.ToSoftObjectPath().ToString());
        return false;
    }

    /*Starting a dialogue that is already playing would jump back to its first node and cut the line
    currently being spoken*/
    if (dialogue->IsDialogueStarted()) {
        UE_LOG(ACFLog, Warning, TEXT("ACF Start World Dialogue: %s is already playing on %s."),
            *dialogue->GetName(), *ownerActor->GetName());
        return false;
    }

    UADSDialogueSubsystem* dialogueSubsystem = GEngine ? GEngine->GetEngineSubsystem<UADSDialogueSubsystem>() : nullptr;
    if (!dialogueSubsystem) {
        return false;
    }

    /*The owner of the node is always the first speaker, so a single voice dialogue needs no setup at all*/
    TArray<AActor*> participants;
    participants.Add(ownerActor);
    for (const TSoftObjectPtr<AActor>& additionalParticipant : AdditionalParticipants) {
        AActor* participantActor = additionalParticipant.Get();
        if (IsValid(participantActor)) {
            participants.AddUnique(participantActor);
        } else {
            UE_LOG(ACFLog, Warning, TEXT("ACF Start World Dialogue: participant %s is not loaded, its lines will be skipped."),
                *additionalParticipant.ToSoftObjectPath().ToString());
        }
    }

    return dialogueSubsystem->StartWorldDialogueFromActors(participants, dialogue);
}

UADSWorldDialogue* UACFStartWorldDialogueAction::GetOrCreateDialogueInstance(AActor* ownerActor)
{
    if (!IsValid(ownerActor)) {
        return nullptr;
    }

    /*A graph played again on the same owner reuses its instance, so the dialogue is duplicated only once*/
    if (IsValid(DialogueInstance) && DialogueInstance->GetOuter() == ownerActor) {
        return DialogueInstance;
    }

    UADSWorldDialogue* sourceDialogue = WorldDialogue.LoadSynchronous();
    if (!IsValid(sourceDialogue)) {
        return nullptr;
    }

    /*A dialogue holds the node it is on while it plays: the asset is duplicated under the actor that owns
    this node, so the asset keeps no runtime state and the dialogue's owner is the owner of the node*/
    DialogueInstance = DuplicateObject<UADSWorldDialogue>(sourceDialogue, ownerActor);
    return DialogueInstance;
}
