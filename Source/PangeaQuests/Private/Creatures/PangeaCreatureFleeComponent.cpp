#include "Creatures/PangeaCreatureFleeComponent.h"

#include "AIController.h"
#include "BrainComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

#include "ACFAIController.h"
#include "ACFGASStatisticsComponent.h"
#include "Actors/ACFCharacter.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Components/ACFGroupAIComponent.h"
#include "Game/ACFDamageType.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaFlee, Log, All);

UPangeaCreatureFleeComponent::UPangeaCreatureFleeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPangeaCreatureFleeComponent::Flee(AActor* Threat)
{
	AACFCharacter* const Creature = GetCreature();
	if (bFleeing || Creature == nullptr || !Creature->HasAuthority() || !Creature->IsAlive())
	{
		return;
	}

	bFleeing = true;
	FleeThreat = IsValid(Threat) ? Threat : FindNearestPlayerPawn(TNumericLimits<float>::Max(), false);
	GetWorld()->GetTimerManager().ClearTimer(CheckTimer);

	// Leave the spawn group before the AI changes, so the group stops counting and commanding this creature.
	AACFAIController* const AIController = Cast<AACFAIController>(Creature->GetController());
	if (AIController != nullptr && AIController->GetGroup() != nullptr)
	{
		AIController->GetGroup()->RemoveAgentFromGroup(Creature);
	}

	if (FleeTeam.IsValid())
	{
		IACFEntityInterface::Execute_AssignTeamToEntity(Creature, FleeTeam);
	}

	// The behaviour tree would pull the creature back into combat, so it stops thinking and only runs.
	if (AIController != nullptr)
	{
		AIController->SetTarget(nullptr);
		if (UBrainComponent* const Brain = AIController->GetBrainComponent())
		{
			Brain->StopLogic(TEXT("Pangea flee"));
		}
	}

	if (UACFCharacterMovementComponent* const Movement = Creature->FindComponentByClass<UACFCharacterMovementComponent>())
	{
		Movement->SetLocomotionState(ELocomotionState::ESprint);
	}

	UE_LOG(LogPangeaFlee, Log, TEXT("%s flees from %s."), *Creature->GetName(), *GetNameSafe(FleeThreat.Get()));
	OnFleeStarted.Broadcast(this);

	RunAway();
	FTimerManager& TimerManager = GetWorld()->GetTimerManager();
	TimerManager.SetTimer(RepathTimer, this, &UPangeaCreatureFleeComponent::RunAway, 1.5f, true);
	TimerManager.SetTimer(DespawnTimer, this, &UPangeaCreatureFleeComponent::FinishFlight, DespawnSeconds, false);
}

void UPangeaCreatureFleeComponent::SetLeavesWorld(const bool bNewLeavesWorld)
{
	bLeavesWorld = bNewLeavesWorld;
}

bool UPangeaCreatureFleeComponent::IsFleeing() const
{
	return bFleeing;
}

bool UPangeaCreatureFleeComponent::HasFled() const
{
	return bFled;
}

void UPangeaCreatureFleeComponent::BeginPlay()
{
	Super::BeginPlay();

	AACFCharacter* const Creature = GetCreature();
	if (Creature == nullptr || !Creature->HasAuthority())
	{
		return;
	}

	Creature->OnDamageReceived.AddUniqueDynamic(this, &UPangeaCreatureFleeComponent::HandleDamageReceived);
	GetWorld()->GetTimerManager().SetTimer(CheckTimer, this, &UPangeaCreatureFleeComponent::CheckAwareness, CheckInterval, true);
}

void UPangeaCreatureFleeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	if (AACFCharacter* const Creature = GetCreature())
	{
		Creature->OnDamageReceived.RemoveDynamic(this, &UPangeaCreatureFleeComponent::HandleDamageReceived);
	}

	Super::EndPlay(EndPlayReason);
}

void UPangeaCreatureFleeComponent::HandleDamageReceived(const FACFDamageEvent& DamageEvent)
{
	const AACFCharacter* const Creature = GetCreature();
	if (bFleeing || Creature == nullptr || !Creature->IsAlive())
	{
		return;
	}

	// Awareness comes from the last check: by now the AI controller may already have targeted the attacker.
	const bool bHitFromStealth = bFleeWhenHitUnaware && !bAwareAtLastCheck;

	const UACFGASStatisticsComponent* const Statistics = Creature->GetStatisticsComponent();
	const float HealthFraction = Statistics != nullptr ? Statistics->GetNormalizedValueForStatitstic(UACFFunctionLibrary::GetHealthTag()) : 1.0f;
	const bool bBadlyHurt = FleeHealthFraction > 0.0f && HealthFraction <= FleeHealthFraction;

	if (bHitFromStealth || bBadlyHurt)
	{
		Flee(DamageEvent.DamageDealer);
	}
}

void UPangeaCreatureFleeComponent::CheckAwareness()
{
	bAwareAtLastCheck = IsCreatureAware();
	if (bAwareAtLastCheck || StealthApproachRadius <= 0.0f)
	{
		return;
	}

	if (AActor* const Sneaker = FindNearestPlayerPawn(StealthApproachRadius, true))
	{
		Flee(Sneaker);
	}
}

void UPangeaCreatureFleeComponent::RunAway()
{
	AACFCharacter* const Creature = GetCreature();
	AAIController* const AIController = Creature != nullptr ? Cast<AAIController>(Creature->GetController()) : nullptr;
	if (AIController == nullptr || !Creature->IsAlive())
	{
		return;
	}

	const FVector From = Creature->GetActorLocation();
	FVector Away = FleeThreat.IsValid() ? From - FleeThreat->GetActorLocation() : Creature->GetActorForwardVector();
	Away.Z = 0.0f;
	if (!Away.Normalize())
	{
		Away = Creature->GetActorForwardVector();
	}

	FVector Destination = From + Away * FleeDistance;
	FNavLocation NavLocation;
	const UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (Navigation != nullptr && Navigation->GetRandomReachablePointInRadius(Destination, FleeDistance * 0.25f, NavLocation))
	{
		Destination = NavLocation.Location;
	}

	AIController->MoveToLocation(Destination, 100.0f, false);
}

void UPangeaCreatureFleeComponent::FinishFlight()
{
	AACFCharacter* const Creature = GetCreature();
	if (Creature == nullptr || !Creature->IsAlive())
	{
		return;
	}

	bFled = true;
	GetWorld()->GetTimerManager().ClearTimer(RepathTimer);
	if (!bLeavesWorld)
	{
		bFleeing = false;
		AAIController* const AIController = Cast<AAIController>(Creature->GetController());
		if (UBrainComponent* const Brain = AIController != nullptr ? AIController->GetBrainComponent() : nullptr)
		{
			AIController->StopMovement();
			Brain->RestartLogic();
		}

		if (UACFCharacterMovementComponent* const Movement = Creature->FindComponentByClass<UACFCharacterMovementComponent>())
		{
			Movement->SetLocomotionState(ELocomotionState::EWalk);
		}

		// Last, because the listener may destroy this component.
		OnFled.Broadcast(this);
		return;
	}

	UE_LOG(LogPangeaFlee, Log, TEXT("%s fled and leaves the world."), *Creature->GetName());
	OnFled.Broadcast(this);

	if (AController* const Controller = Creature->GetController())
	{
		Controller->Destroy();
	}

	Creature->Destroy();
}

AACFCharacter* UPangeaCreatureFleeComponent::GetCreature() const
{
	return Cast<AACFCharacter>(GetOwner());
}

bool UPangeaCreatureFleeComponent::IsCreatureAware() const
{
	const AACFCharacter* const Creature = GetCreature();
	const AACFAIController* const AIController = Creature != nullptr ? Cast<AACFAIController>(Creature->GetController()) : nullptr;
	return AIController != nullptr && (AIController->HasTarget() || AIController->IsInBattle());
}

AActor* UPangeaCreatureFleeComponent::FindNearestPlayerPawn(const float MaxDistance, const bool bCrouchedOnly) const
{
	const AActor* const Owner = GetOwner();
	AActor* Nearest = nullptr;
	float NearestDistanceSquared = FMath::Square(MaxDistance);

	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		const APlayerController* const PlayerController = Iterator->Get();
		ACharacter* const PlayerCharacter = PlayerController != nullptr ? PlayerController->GetCharacter() : nullptr;
		if (PlayerCharacter != nullptr && (!bCrouchedOnly || PlayerCharacter->bIsCrouched))
		{
			const float DistanceSquared = FVector::DistSquared(PlayerCharacter->GetActorLocation(), Owner->GetActorLocation());
			if (DistanceSquared <= NearestDistanceSquared)
			{
				Nearest = PlayerCharacter;
				NearestDistanceSquared = DistanceSquared;
			}
		}
	}

	return Nearest;
}
