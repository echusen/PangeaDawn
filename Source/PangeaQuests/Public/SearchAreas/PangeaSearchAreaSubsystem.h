#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "PangeaSearchAreaSubsystem.generated.h"

class APangeaSearchArea;

DECLARE_MULTICAST_DELEGATE_OneParam(FPangeaOnAreaSearchedNative, APangeaSearchArea&);

/**
 * Keeps track of the search areas in the world and of which search groups a running objective is looking for.
 *
 * Areas register themselves. Search objectives activate their group while they run, which is what lets an area be
 * searched, and listen to OnAreaSearched to decide when they complete.
 */
UCLASS()
class PANGEAQUESTS_API UPangeaSearchAreaSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** True while at least one running objective searches this group. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Search Area")
	bool IsSearchGroupActive(FGameplayTag SearchGroup) const;

	/** Areas of the group that exist in the world and have been neither searched nor excluded. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Search Area")
	int32 GetUnsearchedAreaCount(FGameplayTag SearchGroup) const;

	/**
	 * Leaves only the group's preferred areas in play and excludes the others, so the search offers one area.
	 * Does nothing, with a warning, when the group has no preferred area.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Search Area")
	void ExcludeNonPreferredAreas(FGameplayTag SearchGroup);

	void RegisterArea(APangeaSearchArea& Area);
	void UnregisterArea(const APangeaSearchArea& Area);

	/** Starts a search of the group. Areas the player already stands in are searched at once. Calls are counted. */
	void ActivateSearchGroup(const FGameplayTag& SearchGroup);

	/** Ends one search of the group started by ActivateSearchGroup. */
	void DeactivateSearchGroup(const FGameplayTag& SearchGroup);

	/** Called by an area when it is searched. */
	void NotifyAreaSearched(APangeaSearchArea& Area);

	/** Broadcast after an area is searched. */
	FPangeaOnAreaSearchedNative OnAreaSearched;

private:
	TArray<TWeakObjectPtr<APangeaSearchArea>> Areas;
	TMap<FGameplayTag, int32> ActiveSearchCounts;
};
