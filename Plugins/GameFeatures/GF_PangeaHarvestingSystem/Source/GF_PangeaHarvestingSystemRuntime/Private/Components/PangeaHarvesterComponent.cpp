#include "Components/PangeaHarvesterComponent.h"

#include "Animation/AnimMontage.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"

#include "Actors/PangeaHarvestable.h"
#include "Components/ACFInteractableComponent.h"
#include "Components/ACFInteractionComponent.h"
#include "Interfaces/ACFInteractableInterface.h"

UPangeaHarvesterComponent::UPangeaHarvesterComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f;
	InteractAction = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/AscentCombatFramework/Input/ACFInteractInput.ACFInteractInput")));
}

void UPangeaHarvesterComponent::BeginPlay()
{
	Super::BeginPlay();

	LoadedInteractAction = InteractAction.LoadSynchronous();
	if (const AActor* const Owner = GetOwner())
	{
		Interaction = Owner->FindComponentByClass<UACFInteractionComponent>();
	}

	// Without either piece there is nothing to repeat; AI pawns, for example, have no interact input.
	SetComponentTickEnabled(LoadedInteractAction != nullptr && Interaction.IsValid());
}

void UPangeaHarvesterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APawn* const Pawn = GetOwner<APawn>();
	UACFInteractionComponent* const InteractionComponent = Interaction.Get();
	if (Pawn == nullptr || InteractionComponent == nullptr || !Pawn->IsLocallyControlled())
	{
		return;
	}

	UpdateProgress(DeltaTime);

	AActor* const InteractingActor = InteractionComponent->GetCurrentInteractingActor();
	if (InteractingActor != nullptr)
	{
		SwingTarget = Cast<APangeaHarvestable>(InteractingActor);
		if (ProgressTarget != SwingTarget)
		{
			ProgressTarget = SwingTarget;
			DisplayedProgress = 0.0f;
		}

		return;
	}

	if (!IsInteractHeld(*Pawn))
	{
		ProgressTarget = nullptr;
	}

	APangeaHarvestable* const Target = SwingTarget.Get();
	if (Target == nullptr)
	{
		return;
	}

	if (!IsInteractHeld(*Pawn))
	{
		SwingTarget = nullptr;
		return;
	}

	// The swing ended with the key still held; the node accepts the next one a frame or so later, so keep waiting for it.
	// ACF focuses the closest interactable, which can be the branches another tree dropped, so take the focus back.
	const UACFInteractableComponent* const Interactable = Target->FindComponentByClass<UACFInteractableComponent>();
	if (InteractionComponent->IsOverlappingActor(Target) && IACFInteractableInterface::Execute_CanBeInteracted(Target, Pawn)
		&& (Interactable == nullptr || Interactable->CanBeInteracted(Pawn)))
	{
		SwingTarget = nullptr;
		InteractionComponent->SetCurrentBestInteractable(Target);
		InteractionComponent->Interact();
	}
}

bool UPangeaHarvesterComponent::IsHarvesting() const
{
	return ProgressTarget.IsValid() && !ProgressTarget->IsHarvested();
}

void UPangeaHarvesterComponent::UpdateProgress(const float DeltaTime)
{
	const APangeaHarvestable* const Target = ProgressTarget.Get();
	if (Target == nullptr)
	{
		return;
	}

	// Fill towards the next hit at the pace of the swings, but never show less than the hits that landed.
	const UACFInteractableComponent* const Interactable = Target->FindComponentByClass<UACFInteractableComponent>();
	const UAnimMontage* const Swing = Interactable != nullptr ? Interactable->GetInteractionMontageOverride() : nullptr;
	const float SwingSeconds = Swing != nullptr ? FMath::Max(Swing->GetPlayLength(), 0.1f) : 1.0f;
	const float ProgressPerSwing = Target->GetProgressPerSwing();
	const float LandedProgress = Target->GetHarvestProgress();
	const float NextProgress = FMath::Min(LandedProgress + ProgressPerSwing, 1.0f);
	DisplayedProgress = FMath::Max(LandedProgress, FMath::FInterpConstantTo(DisplayedProgress, NextProgress, DeltaTime, ProgressPerSwing / SwingSeconds));
}

bool UPangeaHarvesterComponent::IsInteractHeld(const APawn& Pawn) const
{
	const APlayerController* const PlayerController = Pawn.GetController<APlayerController>();
	const UEnhancedPlayerInput* const PlayerInput = PlayerController != nullptr ? Cast<UEnhancedPlayerInput>(PlayerController->PlayerInput) : nullptr;
	return PlayerInput != nullptr && PlayerInput->GetActionValue(LoadedInteractAction).Get<bool>();
}
