#include "WorldState/PangeaSetWorldStateAction.h"

#include "Engine/World.h"

#include "WorldState/PangeaWorldStateSubsystem.h"

void UPangeaSetWorldStateAction::ExecuteAction_Implementation(APlayerController* PlayerController, UAGSGraphNode* InNodeOwner)
{
	Super::ExecuteAction_Implementation(PlayerController, InNodeOwner);

	// Dialogue and quest actions can run on clients too; the world state belongs to the server.
	const UWorld* const World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_Client)
	{
		return;
	}

	UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(World);
	if (WorldState == nullptr)
	{
		return;
	}

	if (Operation == EPangeaWorldStateOperation::Add)
	{
		WorldState->AddValue(Key, Value);
	}
	else
	{
		WorldState->SetValue(Key, Value);
	}
}
