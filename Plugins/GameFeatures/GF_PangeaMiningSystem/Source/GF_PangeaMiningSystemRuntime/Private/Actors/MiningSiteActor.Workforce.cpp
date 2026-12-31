#include "Actors/MiningSiteActor.h"

#include "GameFramework/PlayerController.h"

#include "Actors/ACFCharacter.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/MiningSiteComponent.h"
#include "Settings/PangeaMiningSettings.h"

bool AMiningSiteActor::CanRecruitFromInteraction(APawn* InteractingPawn) const
{
	return IsPlayerInReach(InteractingPawn) && MiningSiteComponent != nullptr
		&& MiningSiteComponent->CanRecruitWorker(ResolveUpgradeCostContext(InteractingPawn));
}

bool AMiningSiteActor::IsPlayerInReach(const APawn* InteractingPawn) const
{
	const APlayerController* const Player = IsValid(InteractingPawn) ? Cast<APlayerController>(InteractingPawn->GetController()) : nullptr;
	return Player != nullptr && Player->GetPawn() == InteractingPawn
		&& FVector::DistSquared(InteractingPawn->GetActorLocation(), GetActorLocation()) <= FMath::Square(GetDefault<UPangeaMiningSettings>()->ManageReach);
}

bool AMiningSiteActor::HandleCreatureInteraction(const APawn* InteractingPawn, const FString& InteractionType)
{
	const FString AssignPrefix = TEXT("Mining.AssignCreature:");
	const bool bRelease = InteractionType == TEXT("Mining.ReleaseCreature");
	if (!bRelease && !InteractionType.StartsWith(AssignPrefix))
	{
		return false;
	}

	if (!HasAuthority() || !IsPlayerInReach(InteractingPawn) || MiningSiteComponent == nullptr)
	{
		return true;
	}

	if (bRelease)
	{
		MiningSiteComponent->ReleaseCreature();
		return true;
	}

	FGuid CreatureId;
	if (FGuid::Parse(InteractionType.RightChop(AssignPrefix.Len()), CreatureId))
	{
		for (APDDinosaurBase* const Creature : MiningSiteComponent->GetAssignableCreatures())
		{
			if (IPDCreatureIdentityInterface::Execute_GetCreatureId(Creature) == CreatureId)
			{
				MiningSiteComponent->AssignCreature(Creature);
				break;
			}
		}
	}

	return true;
}

void AMiningSiteActor::HandleWorkerDeath(AACFCharacter* Worker)
{
	if (!HasAuthority() || !IsValid(Worker) || !SpawnedWorkerActors.Contains(Worker) || Worker->ActorHasTag(TEXT("Mining.WorkerDeathRecorded"))
		|| MiningSiteComponent == nullptr)
	{
		return;
	}

	Worker->Tags.AddUnique(TEXT("Mining.WorkerDeathRecorded")); // Before nested delegates/cleanup.
	MiningSiteComponent->RecordWorkerDeath();
}

void AMiningSiteActor::HandleMiningDayEnded(int64 CompletedDay, int32 LostWorkers)
{
	if (!HasAuthority() || LostWorkers <= 0)
	{
		return;
	}

	// Economic state is already committed. Use the supported ACF death path for visible actors;
	// suppress its second accounting callback. Offscreen vacancies need no spawned victim pawn.
	TArray<TObjectPtr<AActor>> Workers = SpawnedWorkerActors;
	while (!Workers.IsEmpty() && LostWorkers > 0)
	{
		// Conditional on the independent-roll loss count, victims are uniform among
		// interchangeable miners; never systematically kill the final station first.
		const int32 Index = FMath::RandHelper(Workers.Num());
		AACFCharacter* const Worker = Cast<AACFCharacter>(Workers[Index]);
		Workers.RemoveAtSwap(Index);

		if (!IsValid(Worker) || !Worker->IsAlive() || Worker->ActorHasTag(TEXT("Mining.WorkerDeathRecorded")))
		{
			continue;
		}

		Worker->Tags.AddUnique(TEXT("Mining.WorkerDeathRecorded"));
		Worker->KillCharacter();
		--LostWorkers;
	}
}

void AMiningSiteActor::HandleWorkforceChanged()
{
	RefreshPresentationActors();
	UpdatePresentationActorMovement();
	UpdateStatusText();
}
