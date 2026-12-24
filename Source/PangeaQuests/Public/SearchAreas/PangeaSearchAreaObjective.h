#pragma once

#include "CoreMinimal.h"
#include "AQSQuestObjective.h"
#include "GameplayTagContainer.h"
#include "SearchAreas/PangeaSearchCompletion.h"
#include "PangeaSearchAreaObjective.generated.h"

class AActor;
class APangeaSearchArea;

/**
 * Quest objective: search the areas of a group (APangeaSearchArea) until the right one turns up.
 *
 * FirstArea completes on whichever area the player searches first ("Hm... no axe around here", board N0069).
 * LastArea completes only on the last unsearched area, so the item is always in the area searched last (n_731877).
 * Point the objective's ETag targets at the areas' quest target tag so they show on the map.
 */
UCLASS(meta = (DisplayName = "Pangea Search Area Objective"))
class PANGEAQUESTS_API UPangeaSearchAreaObjective : public UAQSQuestObjective
{
	GENERATED_BODY()

protected:
	virtual void OnObjectiveStarted_Implementation() override;
	virtual void OnObjectiveCompleted_Implementation() override;
	virtual void OnObjectiveInterrupted_Implementation() override;

	/** Search group of the areas this objective searches. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Search Area", meta = (Categories = "Pangea.SearchArea"))
	FGameplayTag SearchGroup;

	/** Which searched area completes the objective. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Search Area")
	EPangeaSearchCompletion Completion = EPangeaSearchCompletion::FirstArea;

	/**
	 * While this world-state flag is set, only the group's preferred area takes part and the others are excluded.
	 * Board n_964452: a reassured Scared Woman narrows the axe search to one area.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Search Area", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag SingleAreaWhenSet;

	/** When this world-state flag is set, the objective completes at once without a search. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Search Area", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag SkipWhenSet;

	/**
	 * Spawned on the ground at the area where the search succeeds, for example an axe pickup the player then collects.
	 * When the objective completes without a search, it spawns next to the player instead. Empty spawns nothing.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Search Area")
	TSubclassOf<AActor> FoundActorClass;

private:
	void HandleAreaSearched(APangeaSearchArea& Area);
	void CompleteWithFind(const FVector& FindLocation);
	void SpawnFoundActor(const FVector& FindLocation) const;
	void StopSearching();

	FDelegateHandle AreaSearchedHandle;
	bool bSearching = false;
};
