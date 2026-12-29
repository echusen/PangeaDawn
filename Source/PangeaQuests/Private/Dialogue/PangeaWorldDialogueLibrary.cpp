#include "Dialogue/PangeaWorldDialogueLibrary.h"

#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "ADSBaseDialoguePartecipantComponent.h"
#include "ADSDialoguePartecipantComponent.h"
#include "ADSDialogueSubsystem.h"
#include "Graph/ADSGraphNode.h"
#include "Graph/ADSWorldDialogue.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaBark, Log, All);

bool UPangeaWorldDialogueLibrary::PlayWorldDialogue(APlayerController* PlayerController, UADSWorldDialogue* WorldDialogue)
{
	UADSDialogueSubsystem* const Dialogues = GEngine != nullptr ? GEngine->GetEngineSubsystem<UADSDialogueSubsystem>() : nullptr;
	APawn* const PlayerPawn = IsValid(PlayerController) ? PlayerController->GetPawn() : nullptr;
	if (Dialogues == nullptr || !IsValid(PlayerPawn) || !IsValid(WorldDialogue))
	{
		UE_LOG(LogPangeaBark, Warning, TEXT("%s: no dialogue subsystem, player pawn or dialogue."), *GetNameSafe(WorldDialogue));
		return false;
	}

	const UADSBaseDialoguePartecipantComponent* const PlayerParticipant = PlayerPawn->FindComponentByClass<UADSBaseDialoguePartecipantComponent>();
	const FGameplayTag PlayerTag = PlayerParticipant != nullptr ? PlayerParticipant->GetParticipantTag() : FGameplayTag();

	TArray<AActor*> Speakers = { PlayerPawn };
	for (const UAGSGraphNode* const Node : WorldDialogue->GetAllNodes())
	{
		const UADSGraphNode* const DialogueNode = Cast<UADSGraphNode>(Node);
		const FGameplayTag SpeakerTag = DialogueNode != nullptr ? DialogueNode->GetParticipantTag() : FGameplayTag();
		if (SpeakerTag.IsValid() && SpeakerTag != PlayerTag)
		{
			const UADSDialoguePartecipantComponent* const Speaker = Dialogues->FindParticipant(SpeakerTag);
			if (Speaker != nullptr && IsValid(Speaker->GetOwner()))
			{
				Speakers.AddUnique(Speaker->GetOwner());
			}
		}
	}

	if (!Dialogues->StartWorldDialogueFromActors(Speakers, WorldDialogue))
	{
		UE_LOG(LogPangeaBark, Warning, TEXT("ADS refused to start %s."), *WorldDialogue->GetName());
		return false;
	}

	return true;
}
