#include "Actions/PangeaGatedAction.h"

#include "WorldState/PangeaWorldStateSubsystem.h"

bool UPangeaGatedAction::PassesGate() const
{
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this);
	if (WorldState == nullptr)
	{
		return !RunOnlyWhenSet.IsValid();
	}

	if (SkipWhenSet.IsValid() && WorldState->IsSet(SkipWhenSet))
	{
		return false;
	}

	return !RunOnlyWhenSet.IsValid() || WorldState->IsSet(RunOnlyWhenSet);
}

void UPangeaGatedAction::ExecuteAction_Implementation(APlayerController* PlayerController, UAGSGraphNode* InNodeOwner)
{
	Super::ExecuteAction_Implementation(PlayerController, InNodeOwner);

	if (PassesGate())
	{
		ExecuteGatedAction(PlayerController);
	}
}
