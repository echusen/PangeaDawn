#include "Conditions/PangeaStatCondition.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "WorldState/PangeaWorldStateSubsystem.h"

bool UPangeaStatCondition::VerifyCondition_Implementation(APlayerController* PlayerController) const
{
	const APawn* const Player = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
	if (Player == nullptr)
	{
		return false;
	}

	float Points = UPangeaStatLibrary::GetStat(Player, Stat);
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(Player);
	if (Stat == EPangeaStat::Intimidation && WorldState != nullptr)
	{
		// Harsh answers in earlier dialogues give the player a reputation.
		Points += WorldState->GetValue(FGameplayTag::RequestGameplayTag(TEXT("Pangea.WorldState.Intimidation")));
	}

	return Points >= Minimum;
}
