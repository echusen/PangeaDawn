#include "Commands/PangeaCompanionCommands.h"

#include "Navigation/PathFollowingComponent.h"

#include "ACFAIController.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Components/ACFThreatManagerComponent.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Settings/PangeaCompanionSettings.h"

namespace PangeaCompanionCommandHelpers
{
	/** Drops the current fight. Forgetting only the target is not enough: the threat list would hand it back at once. */
	static void LeaveFight(AACFAIController& Controller)
	{
		Controller.GetThreatManager()->RemoveAllThreatenings();
		Controller.SetTarget(nullptr);
	}

	/** Makes State what the creature does now and what it returns to after a fight. */
	static void EnterState(AACFAIController& Controller, const TCHAR* StateName)
	{
		const FGameplayTag State = FGameplayTag::RequestGameplayTag(StateName);
		// A companion belongs to its player, not to the place where it was possessed.
		Controller.DisableReturnHomeCheck();
		Controller.SetDefaultState(State);
		Controller.SetCurrentAIState(State);
	}
} // namespace PangeaCompanionCommandHelpers

void UPangeaCompanionCommand::ExecuteCommand_Implementation(AACFAIController* Controller)
{
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(Controller);

	FinishExecution(Commander != nullptr && Controller->GetPawn() != nullptr && Apply(*Controller, *Commander));
}

bool UPangeaCompanionCommand::Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander)
{
	return false;
}

bool UPangeaFollowCommand::Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander)
{
	PangeaCompanionCommandHelpers::LeaveFight(Controller);
	Controller.SetLeadActorBK(Commander.GetLeader());
	PangeaCompanionCommandHelpers::EnterState(Controller, TEXT("AIState.FollowLead"));
	return true;
}

bool UPangeaStayCommand::Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander)
{
	PangeaCompanionCommandHelpers::LeaveFight(Controller);
	Controller.StopMovement();
	PangeaCompanionCommandHelpers::EnterState(Controller, TEXT("AIState.Wait"));
	return true;
}

bool UPangeaGoThereCommand::Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander)
{
	const APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(Controller.GetPawn());
	if (Creature == nullptr)
	{
		return false;
	}

	PangeaCompanionCommandHelpers::LeaveFight(Controller);
	PangeaCompanionCommandHelpers::EnterState(Controller, TEXT("AIState.Wait"));

	// Entering the state sets its own pace, so the pace for the way comes after it.
	const double StrollDistance = 1500.0;
	const bool bStroll = Creature->IsAtStable() && FVector::Dist2D(Creature->GetActorLocation(), Creature->GetOrderDestination()) < StrollDistance;
	Creature->GetACFCharacterMovementComponent()->SetLocomotionState(bStroll ? ELocomotionState::EWalk : ELocomotionState::EJog);
	const float AcceptanceRadius = 120.0f;
	return Controller.MoveToLocation(Creature->GetOrderDestination(), AcceptanceRadius) != EPathFollowingRequestResult::Failed;
}

bool UPangeaAttackCommand::Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander)
{
	AActor* const Target = Commander.GetAttackTarget();
	if (!IsValid(Target))
	{
		return false;
	}

	// A calm wild creature is nobody's enemy. Provoking it makes both sides fight for real.
	if (APDDinosaurBase* const WildCreature = Cast<APDDinosaurBase>(Target))
	{
		WildCreature->Provoke(Controller.GetPawn());
	}

	if (!Controller.IsEnemyTargetValid(Target))
	{
		return false;
	}

	// More than any single hit adds, so the ordered target stays the first choice.
	Controller.GetThreatManager()->AddThreat(Target, GetDefault<UPangeaCompanionSettings>()->OrderedThreat);
	Controller.SetTarget(Target);
	return true;
}
