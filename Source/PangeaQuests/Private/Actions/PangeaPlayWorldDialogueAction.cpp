#include "Actions/PangeaPlayWorldDialogueAction.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#include "ADSBaseDialoguePartecipantComponent.h"
#include "ADSDialoguePartecipantComponent.h"
#include "ADSDialogueSubsystem.h"
#include "Graph/ADSGraphNode.h"
#include "Graph/ADSWorldDialogue.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaWorldDialogue, Log, All);

void UPangeaPlayWorldDialogueAction::ExecuteGatedAction(APlayerController* PlayerController)
{
	UWorld* const World = GetWorld();
	if (!IsValid(WorldDialogue) || World == nullptr)
	{
		UE_LOG(LogPangeaWorldDialogue, Warning, TEXT("%s: no world dialogue set or no world."), *GetName());
		return;
	}

	const TWeakObjectPtr<APlayerController> WeakPlayerController = PlayerController;
	if (Delay <= 0.0f)
	{
		StartDialogue(WeakPlayerController);
		return;
	}

	World->GetTimerManager().SetTimer(
		DelayTimer, FTimerDelegate::CreateUObject(this, &UPangeaPlayWorldDialogueAction::StartDialogue, WeakPlayerController), Delay, false);
}

void UPangeaPlayWorldDialogueAction::StartDialogue(const TWeakObjectPtr<APlayerController> WeakPlayerController) const
{
	UADSDialogueSubsystem* const Dialogues = GEngine != nullptr ? GEngine->GetEngineSubsystem<UADSDialogueSubsystem>() : nullptr;
	APawn* const PlayerPawn = WeakPlayerController.IsValid() ? WeakPlayerController->GetPawn() : nullptr;
	if (Dialogues == nullptr || !IsValid(PlayerPawn) || !IsValid(WorldDialogue))
	{
		UE_LOG(LogPangeaWorldDialogue, Warning, TEXT("%s: no dialogue subsystem, player pawn or dialogue."), *GetName());
		return;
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
		UE_LOG(LogPangeaWorldDialogue, Warning, TEXT("%s: ADS refused to start %s."), *GetName(), *WorldDialogue->GetName());
	}
}
