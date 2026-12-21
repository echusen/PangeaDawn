#include "SearchAreas/PangeaSearchAreaObjective.h"

#include "Engine/World.h"

#include "SearchAreas/PangeaSearchArea.h"
#include "SearchAreas/PangeaSearchAreaSubsystem.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaSearchArea, Log, All);

void UPangeaSearchAreaObjective::OnObjectiveStarted_Implementation()
{
	Super::OnObjectiveStarted_Implementation();

	UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld());
	if (Subsystem == nullptr || !SearchGroup.IsValid())
	{
		UE_LOG(LogPangeaSearchArea, Warning, TEXT("%s: no search area subsystem or no SearchGroup set."), *GetObjectiveTag().ToString());
		return;
	}

	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(Subsystem->GetWorld());
	if (SingleAreaWhenSet.IsValid() && WorldState != nullptr && WorldState->IsSet(SingleAreaWhenSet))
	{
		Subsystem->ExcludeNonPreferredAreas(SearchGroup);
	}

	if (SkipWhenSet.IsValid() && WorldState != nullptr && WorldState->IsSet(SkipWhenSet))
	{
		UE_LOG(LogPangeaSearchArea, Log, TEXT("%s skipped: %s is set."), *GetObjectiveTag().ToString(), *SkipWhenSet.ToString());
		CompleteObjective();
		return;
	}

	if (Completion == EPangeaSearchCompletion::LastArea && Subsystem->GetUnsearchedAreaCount(SearchGroup) == 0)
	{
		// Everything was searched already (for example by an earlier FirstArea objective): the item is found.
		CompleteObjective();
		return;
	}

	bSearching = true;
	AreaSearchedHandle = Subsystem->OnAreaSearched.AddUObject(this, &UPangeaSearchAreaObjective::HandleAreaSearched);
	Subsystem->ActivateSearchGroup(SearchGroup);
}

void UPangeaSearchAreaObjective::OnObjectiveCompleted_Implementation()
{
	StopSearching();
	Super::OnObjectiveCompleted_Implementation();
}

void UPangeaSearchAreaObjective::OnObjectiveInterrupted_Implementation()
{
	StopSearching();
	Super::OnObjectiveInterrupted_Implementation();
}

void UPangeaSearchAreaObjective::HandleAreaSearched(APangeaSearchArea& Area)
{
	if (!bSearching || Area.GetSearchGroup() != SearchGroup)
	{
		return;
	}

	const UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld());
	const bool bFound = Completion == EPangeaSearchCompletion::FirstArea || (Subsystem != nullptr && Subsystem->GetUnsearchedAreaCount(SearchGroup) == 0);
	if (bFound)
	{
		StopSearching();
		CompleteObjective();
	}
}

void UPangeaSearchAreaObjective::StopSearching()
{
	if (!bSearching)
	{
		return;
	}

	bSearching = false;
	if (UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld()))
	{
		Subsystem->OnAreaSearched.Remove(AreaSearchedHandle);
		Subsystem->DeactivateSearchGroup(SearchGroup);
	}

	AreaSearchedHandle.Reset();
}
