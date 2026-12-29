#include "Definitions/PangeaMovementFragment.h"

#include "GameFramework/Pawn.h"

#include "ACFCCTypes.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "UObject/UObjectIterator.h"
#endif

void UPangeaMovementFragment::ApplyFragment_Implementation(APawn* const Creature)
{
	UACFCharacterMovementComponent* const Movement = Creature != nullptr ? Creature->FindComponentByClass<UACFCharacterMovementComponent>() : nullptr;
	if (Movement == nullptr)
	{
		return;
	}

	Movement->RotationRate.Yaw = TurnRate;
	Movement->MaxAcceleration = Acceleration;
	Movement->BrakingDecelerationWalking = Braking;

	// ACF replicates the speeds.
	if (!Creature->HasAuthority())
	{
		return;
	}

	const float SlowSwim = 0.61f;
	const float FastSwim = 1.63f;
	const ELocomotionState State = Movement->GetTargetLocomotionState();
	Movement->SetLocomotionStateSpeed(ELocomotionState::EWalk, WalkSpeed, SlowSwim * SwimSpeed);
	Movement->SetLocomotionStateSpeed(ELocomotionState::EJog, JogSpeed, SwimSpeed);
	Movement->SetLocomotionStateSpeed(ELocomotionState::ESprint, SprintSpeed, FastSwim * SwimSpeed);

	// ACF takes over a new speed only when the state changes.
	Movement->SetLocomotionState(ELocomotionState::EIdle);
	Movement->SetLocomotionState(State);
}

#if WITH_EDITOR
EDataValidationResult UPangeaMovementFragment::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = Super::IsDataValid(Context);
	if (WalkSpeed < JogSpeed && JogSpeed < SprintSpeed)
	{
		return Result;
	}

	Context.AddError(NSLOCTEXT("PangeaMovement", "Speeds", "Movement: Walk Speed must be below Jog Speed, and Jog Speed below Sprint Speed."));
	return EDataValidationResult::Invalid;
}

void UPangeaMovementFragment::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);

	for (APDDinosaurBase* const Creature : TObjectRange<APDDinosaurBase>())
	{
		if (!Creature->HasActorBegunPlay())
		{
			continue;
		}

		const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Creature);
		if (Definition != nullptr && Definition->GetFragment<UPangeaMovementFragment>() == this)
		{
			ApplyFragment(Creature);
		}
	}
}
#endif
