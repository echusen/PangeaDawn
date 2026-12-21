#include "ACF/PangeaDialogueLibrary.h"

#include "ADSBaseDialoguePartecipantComponent.h"
#include "ADSDialoguePartecipantComponent.h"
#include "ADSDialogueSubsystem.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Graph/ADSDialogue.h"
#include "Graph/ADSGraphNode.h"

namespace PangeaDialogueLibrary
{
    void AddSpeakerTags(const UADSDialogue* Dialogue, FGameplayTagContainer& OutTags)
    {
        if (!IsValid(Dialogue))
        {
            return;
        }

        for (const UAGSGraphNode* const Node : Dialogue->GetAllNodes())
        {
            const UADSGraphNode* const DialogueNode = Cast<UADSGraphNode>(Node);
            if (IsValid(DialogueNode) && DialogueNode->GetParticipantTag().IsValid())
            {
                OutTags.AddTag(DialogueNode->GetParticipantTag());
            }
        }
    }

    void AddParticipant(AActor* Actor, TArray<AActor*>& OutActors, FGameplayTagContainer& OutCoveredTags)
    {
        if (!IsValid(Actor) || OutActors.Contains(Actor))
        {
            return;
        }

        OutActors.Add(Actor);
        if (const UADSBaseDialoguePartecipantComponent* const Participant =
                Actor->FindComponentByClass<UADSBaseDialoguePartecipantComponent>())
        {
            OutCoveredTags.AddTag(Participant->GetParticipantTag());
        }
    }
} // namespace PangeaDialogueLibrary

TArray<AActor*> UPangeaDialogueLibrary::GatherDialogueParticipants(AActor* Interactor, AActor* DialogueOwner)
{
    TArray<AActor*> Participants;
    FGameplayTagContainer CoveredTags;
    PangeaDialogueLibrary::AddParticipant(Interactor, Participants, CoveredTags);
    PangeaDialogueLibrary::AddParticipant(DialogueOwner, Participants, CoveredTags);

    const UADSDialoguePartecipantComponent* const OwnerDialogues =
        IsValid(DialogueOwner) ? DialogueOwner->FindComponentByClass<UADSDialoguePartecipantComponent>() : nullptr;
    UADSDialogueSubsystem* const Subsystem = GEngine != nullptr ? GEngine->GetEngineSubsystem<UADSDialogueSubsystem>() : nullptr;
    if (OwnerDialogues == nullptr || Subsystem == nullptr)
    {
        return Participants;
    }

    FGameplayTagContainer SpeakerTags;
    for (const UADSDialogue* const Dialogue : OwnerDialogues->GetAllDialogues())
    {
        PangeaDialogueLibrary::AddSpeakerTags(Dialogue, SpeakerTags);
    }
    PangeaDialogueLibrary::AddSpeakerTags(OwnerDialogues->GetFirstDialogueObjective(), SpeakerTags);

    // ADS keys participants by tag, so a tag the interactor or owner already covers must not be added again:
    // a second actor with the same tag (another player, say) would replace the first one in the dialogue.
    for (const FGameplayTag& SpeakerTag : SpeakerTags)
    {
        if (CoveredTags.HasTagExact(SpeakerTag))
        {
            continue;
        }

        const UADSDialoguePartecipantComponent* const Speaker = Subsystem->FindParticipant(SpeakerTag);
        if (IsValid(Speaker) && Speaker->GetWorld() == DialogueOwner->GetWorld())
        {
            PangeaDialogueLibrary::AddParticipant(Speaker->GetOwner(), Participants, CoveredTags);
        }
    }

    return Participants;
}
