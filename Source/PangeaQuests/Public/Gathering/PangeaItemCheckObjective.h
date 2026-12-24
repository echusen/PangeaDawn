#pragma once

#include "CoreMinimal.h"
#include "AQSQuestObjective.h"
#include "Items/ACFItem.h"
#include "PangeaItemCheckObjective.generated.h"

class UACFInventoryComponent;

/**
 * Quest objective: complete once the local player's inventory holds every item in ItemsToCheck.
 *
 * Replaces ACF's ACF_MultiItemCheckerObjective_BP. That objective clears every listener of the inventory's
 * OnItemAdded when it completes, so a second item objective that is active at the same time never completes. This
 * one polls the inventory instead, which also counts items the player already held when the objective started.
 */
UCLASS(meta = (DisplayName = "Pangea Item Check Objective"))
class PANGEAQUESTS_API UPangeaItemCheckObjective : public UAQSQuestObjective
{
	GENERATED_BODY()

public:
	virtual FText GetObjectiveName_Implementation() const override;

protected:
	virtual void OnObjectiveStarted_Implementation() override;
	virtual void OnObjectiveCompleted_Implementation() override;
	virtual void OnObjectiveInterrupted_Implementation() override;

	/** Items, with counts, the player must hold. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Items")
	TArray<FBaseItem> ItemsToCheck;

	/** Seconds between inventory checks. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Items", meta = (ClampMin = "0.1", Units = "s"))
	float CheckInterval = 0.5f;

private:
	void CheckInventory();
	void StopChecking();
	UACFInventoryComponent* FindInventory() const;

	FTimerHandle CheckTimer;

	/** Held count per ItemsToCheck entry at the last check, capped at the required count. Drives the progress text. */
	TArray<int32> HeldCounts;
};
