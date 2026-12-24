#include "Gathering/PangeaItemCheckObjective.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#include "ACFItemSystemFunctionLibrary.h"
#include "ADSBaseDialoguePartecipantComponent.h"
#include "Components/ACFInventoryComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaItemCheck, Log, All);

FText UPangeaItemCheckObjective::GetObjectiveName_Implementation() const
{
	FString Name = GetRawName().ToString();
	for (int32 Index = 0; Index < ItemsToCheck.Num(); ++Index)
	{
		const FBaseItem& Item = ItemsToCheck[Index];
		FItemDescriptor ItemData;
		const FText ItemName = UACFItemSystemFunctionLibrary::GetItemData(Item.ItemClass, ItemData) ? ItemData.Name : FText::GetEmpty();
		const int32 Held = HeldCounts.IsValidIndex(Index) ? HeldCounts[Index] : 0;
		Name += FString::Printf(TEXT("\n%s %d/%d"), *ItemName.ToString(), Held, Item.Count);
	}
	return FText::FromString(Name);
}

void UPangeaItemCheckObjective::OnObjectiveStarted_Implementation()
{
	Super::OnObjectiveStarted_Implementation();

	UWorld* const World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_Client)
	{
		return;
	}

	HeldCounts.Init(0, ItemsToCheck.Num());
	// No immediate check: while the quest is still starting, AQS ignores CompleteObjective (the quest is not in
	// progress yet), so items the player already holds are picked up by the first timer tick instead.
	World->GetTimerManager().SetTimer(CheckTimer, this, &UPangeaItemCheckObjective::CheckInventory, CheckInterval, true);
}

void UPangeaItemCheckObjective::OnObjectiveCompleted_Implementation()
{
	StopChecking();
	Super::OnObjectiveCompleted_Implementation();
}

void UPangeaItemCheckObjective::OnObjectiveInterrupted_Implementation()
{
	StopChecking();
	Super::OnObjectiveInterrupted_Implementation();
}

void UPangeaItemCheckObjective::CheckInventory()
{
	const UACFInventoryComponent* const Inventory = FindInventory();
	if (Inventory == nullptr)
	{
		// The pawn can be missing for a moment (respawn, possession change); the next tick retries.
		return;
	}

	// ACF's talk-to objective clears every listener of the NPC's OnDialogueEnded when its own dialogue ends. Completing here
	// during that dialogue could start the next talk-to objective on the same NPC, which would then never hear the end of
	// any dialogue. Wait until the player is free.
	const UADSBaseDialoguePartecipantComponent* const Dialogue = Inventory->GetOwner()->FindComponentByClass<UADSBaseDialoguePartecipantComponent>();
	if (Dialogue != nullptr && Dialogue->IsInDialogue())
	{
		return;
	}

	bool bChanged = false;
	bool bComplete = true;
	for (int32 Index = 0; Index < ItemsToCheck.Num(); ++Index)
	{
		const FBaseItem& Item = ItemsToCheck[Index];
		const int32 Held = FMath::Min(Inventory->GetTotalCountOfItemsByClass(Item.ItemClass), Item.Count);
		bChanged |= HeldCounts[Index] != Held;
		HeldCounts[Index] = Held;
		bComplete &= Held >= Item.Count;
	}

	if (bComplete)
	{
		UE_LOG(LogPangeaItemCheck, Log, TEXT("%s: all items held, completing."), *GetObjectiveTag().ToString());
		// OnObjectiveCompleted stops the timer; if AQS refuses the completion, the next tick tries again.
		CompleteObjective();
	}
	else if (bChanged)
	{
		// Repetitions stay at 0; setting them only makes the quest system broadcast an update so trackers refresh the name.
		SetCurrentRepetitions(0);
	}
}

void UPangeaItemCheckObjective::StopChecking()
{
	if (const UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}
}

UACFInventoryComponent* UPangeaItemCheckObjective::FindInventory() const
{
	const APlayerController* const PlayerController = GetLocalPlayerController();
	const APawn* const Pawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
	return Pawn != nullptr ? Pawn->FindComponentByClass<UACFInventoryComponent>() : nullptr;
}
