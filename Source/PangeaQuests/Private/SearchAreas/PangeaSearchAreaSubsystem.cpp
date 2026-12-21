#include "SearchAreas/PangeaSearchAreaSubsystem.h"

#include "SearchAreas/PangeaSearchArea.h"

bool UPangeaSearchAreaSubsystem::IsSearchGroupActive(const FGameplayTag SearchGroup) const
{
	const int32* const Count = ActiveSearchCounts.Find(SearchGroup);
	return SearchGroup.IsValid() && Count != nullptr && *Count > 0;
}

int32 UPangeaSearchAreaSubsystem::GetUnsearchedAreaCount(const FGameplayTag SearchGroup) const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<APangeaSearchArea>& Area : Areas)
	{
		if (Area.IsValid() && Area->GetSearchGroup() == SearchGroup && !Area->IsSearched() && !Area->IsExcluded())
		{
			++Count;
		}
	}

	return Count;
}

void UPangeaSearchAreaSubsystem::ExcludeNonPreferredAreas(const FGameplayTag SearchGroup)
{
	const bool bHasPreferredArea = Areas.ContainsByPredicate([&SearchGroup](const TWeakObjectPtr<APangeaSearchArea>& Area)
	{ return Area.IsValid() && Area->GetSearchGroup() == SearchGroup && Area->IsPreferredArea(); });
	if (!bHasPreferredArea)
	{
		UE_LOG(LogTemp, Warning, TEXT("Pangea search: group %s has no preferred area, every area stays in play."), *SearchGroup.ToString());
		return;
	}

	for (const TWeakObjectPtr<APangeaSearchArea>& Area : Areas)
	{
		if (Area.IsValid() && Area->GetSearchGroup() == SearchGroup && !Area->IsPreferredArea())
		{
			Area->Exclude();
		}
	}
}

void UPangeaSearchAreaSubsystem::RegisterArea(APangeaSearchArea& Area)
{
	Areas.AddUnique(&Area);
}

void UPangeaSearchAreaSubsystem::UnregisterArea(const APangeaSearchArea& Area)
{
	Areas.RemoveAll([&Area](const TWeakObjectPtr<APangeaSearchArea>& Entry) { return !Entry.IsValid() || Entry.Get() == &Area; });
}

void UPangeaSearchAreaSubsystem::ActivateSearchGroup(const FGameplayTag& SearchGroup)
{
	if (!SearchGroup.IsValid())
	{
		return;
	}

	ActiveSearchCounts.FindOrAdd(SearchGroup)++;

	// Copy: a search can complete an objective, which may end this search and change the list.
	const TArray<TWeakObjectPtr<APangeaSearchArea>> AreasCopy = Areas;
	for (const TWeakObjectPtr<APangeaSearchArea>& Area : AreasCopy)
	{
		if (Area.IsValid() && Area->GetSearchGroup() == SearchGroup && IsSearchGroupActive(SearchGroup))
		{
			Area->SearchIfPlayerInside();
		}
	}
}

void UPangeaSearchAreaSubsystem::DeactivateSearchGroup(const FGameplayTag& SearchGroup)
{
	int32* const Count = ActiveSearchCounts.Find(SearchGroup);
	if (Count == nullptr)
	{
		return;
	}

	*Count = FMath::Max(*Count - 1, 0);
	if (*Count == 0)
	{
		ActiveSearchCounts.Remove(SearchGroup);
	}
}

void UPangeaSearchAreaSubsystem::NotifyAreaSearched(APangeaSearchArea& Area)
{
	OnAreaSearched.Broadcast(Area);
}
