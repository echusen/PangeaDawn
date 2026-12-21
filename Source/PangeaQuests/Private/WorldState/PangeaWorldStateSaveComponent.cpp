#include "WorldState/PangeaWorldStateSaveComponent.h"

#include "WorldState/PangeaWorldStateSubsystem.h"

UPangeaWorldStateSaveComponent::UPangeaWorldStateSaveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPangeaWorldStateSaveComponent::OnComponentSaved()
{
	if (const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this))
	{
		SavedValues = WorldState->GetAllValues();
	}
}

void UPangeaWorldStateSaveComponent::OnComponentLoaded()
{
	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this))
	{
		WorldState->RestoreValues(SavedValues);
	}
}
