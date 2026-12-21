#include "WorldState/PangeaWorldStateCondition.h"

#include "GameFramework/PlayerController.h"

#include "WorldState/PangeaWorldStateSubsystem.h"

bool UPangeaWorldStateCondition::VerifyCondition_Implementation(APlayerController* PlayerController) const
{
	const UObject* const WorldContext = PlayerController != nullptr ? static_cast<const UObject*>(PlayerController) : this;
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(WorldContext);
	const int32 Current = WorldState != nullptr ? WorldState->GetValue(Key) : 0;

	switch (Comparison)
	{
		case EPangeaWorldStateComparison::Equal:
			return Current == Value;
		case EPangeaWorldStateComparison::NotEqual:
			return Current != Value;
		case EPangeaWorldStateComparison::AtLeast:
			return Current >= Value;
		case EPangeaWorldStateComparison::Below:
			return Current < Value;
		default:
			return false;
	}
}
