#include "Actions/PangeaPlayWorldDialogueAction.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#include "Dialogue/PangeaWorldDialogueLibrary.h"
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
	UPangeaWorldDialogueLibrary::PlayWorldDialogue(WeakPlayerController.Get(), WorldDialogue);
}
