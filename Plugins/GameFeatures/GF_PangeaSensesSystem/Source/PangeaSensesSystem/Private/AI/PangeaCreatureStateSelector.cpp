#include "AI/PangeaCreatureStateSelector.h"

#include "GameFramework/Pawn.h"

#include "ACFAIController.h"
#include "Components/ACFAIStateManagerComponent.h"
#include "Components/PangeaSensesComponent.h"

UPangeaCreatureStateSelector::UPangeaCreatureStateSelector()
{
	InvestigateState = FGameplayTag::RequestGameplayTag(TEXT("AIState.Investigate"), false);
	SearchState = FGameplayTag::RequestGameplayTag(TEXT("AIState.Search"), false);
	StalkState = FGameplayTag::RequestGameplayTag(TEXT("AIState.Stalk"), false);
	FleeState = FGameplayTag::RequestGameplayTag(TEXT("AIState.Flee"), false);
}

FGameplayTag UPangeaCreatureStateSelector::SelectState_Implementation(const float DeltaTime)
{
	const AACFAIController* const Controller = GetAIController();
	const APawn* const Body = Controller != nullptr ? Controller->GetPawn() : nullptr;
	if (Body == nullptr)
	{
		return FGameplayTag();
	}

	const UPangeaSensesComponent* const Senses = Body->FindComponentByClass<UPangeaSensesComponent>();
	const FGameplayTag Current = GetStateMachine()->GetCurrentAIState();
	const bool bOwnState = Current.IsValid() && (Current == InvestigateState || Current == SearchState || Current == StalkState || Current == FleeState);
	if (Senses == nullptr || !Senses->IsSensing())
	{
		const FGameplayTag Usual = Super::SelectState_Implementation(DeltaTime);
		// A creature that was tamed in the middle of a hunt must not stay in it.
		return !Usual.IsValid() && bOwnState ? SelectRestState() : Usual;
	}

	const EPangeaInstinct Instinct = Senses->GetInstinct();
	if (Instinct == EPangeaInstinct::Flee)
	{
		return FleeState;
	}

	const FGameplayTag Usual = Super::SelectState_Implementation(DeltaTime);
	if (Usual.IsValid())
	{
		return Usual;
	}

	// On its way home it does not turn around for every noise until it is well inside its area again.
	const double HomeDistance = FVector::Dist(Body->GetActorLocation(), Controller->GetHomeLocation());
	if (Current == ReturnHomeState && HomeDistance > 0.5 * Controller->GetMaxDistanceFromHome())
	{
		return FGameplayTag();
	}

	switch (Instinct)
	{
		case EPangeaInstinct::Watch:
		case EPangeaInstinct::Investigate:
			return InvestigateState;
		case EPangeaInstinct::Search:
			return SearchState;
		case EPangeaInstinct::Stalk:
			return StalkState;
		default:
			return bOwnState || Current == CombatState ? SelectRestState() : FGameplayTag();
	}
}

FGameplayTag UPangeaCreatureStateSelector::SelectRestState() const
{
	AACFAIController* const Controller = GetAIController();
	const bool bFar = FVector::Dist(Controller->GetPawn()->GetActorLocation(), Controller->GetHomeLocation()) > StrollDistance;
	return bFar && Controller->ShouldReturnHome() && !Controller->IsPartOfGroup() ? ReturnHomeState : Controller->GetDefaultAIState();
}
