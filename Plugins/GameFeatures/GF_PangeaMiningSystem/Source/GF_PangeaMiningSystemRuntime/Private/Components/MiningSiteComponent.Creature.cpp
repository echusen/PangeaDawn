#include "Components/MiningSiteComponent.h"

#include "Engine/World.h"
#include "EngineUtils.h"

#include "ACFAIController.h"
#include "ACFGASStatisticsComponent.h"
#include "Characters/PDDinosaurBase.h"
#include "DataAssets/MiningSiteDefinition.h"

float UMiningSiteComponent::GetCreatureBonus(const APDDinosaurBase* Creature) const
{
	if (!IsValid(Creature) || SiteDefinition == nullptr)
	{
		return 0.0f;
	}

	float Bonus = SiteDefinition->UnlistedCreatureBonus;
	for (const TPair<TSubclassOf<APDDinosaurBase>, float>& Entry : SiteDefinition->CreatureBonus)
	{
		if (Entry.Key != nullptr && Creature->IsA(Entry.Key))
		{
			Bonus = Entry.Value;
			break;
		}
	}

	const FGameplayTag StrengthTag = FGameplayTag::RequestGameplayTag(TEXT("RPG.PrimaryAttributes.Strength"));
	const float Strength = Creature->GetStatisticsComponent()->GetCurrentPrimaryAttributeValue(StrengthTag);
	return FMath::Clamp(Bonus + Strength * SiteDefinition->CreatureBonusPerStrength, 0.0f, SiteDefinition->MaxCreatureBonus);
}

TArray<APDDinosaurBase*> UMiningSiteComponent::GetAssignableCreatures() const
{
	TArray<APDDinosaurBase*> Result;
	const AActor* const Owner = GetOwner();
	if (Owner == nullptr || GetWorld() == nullptr || SiteDefinition == nullptr)
	{
		return Result;
	}

	const double Range = SiteDefinition->CreatureAssignRange;
	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		if (Creature->IsTamed() && Creature->IsAlive() && !Creature->IsPlayerControlled() && !Creature->IsAtWork() && !Creature->IsAtStable()
			&& FVector::DistSquared(Creature->GetActorLocation(), Owner->GetActorLocation()) <= Range * Range)
		{
			Result.Add(Creature);
		}
	}

	return Result;
}

bool UMiningSiteComponent::AssignCreature(APDDinosaurBase* Creature)
{
	if (HasAssignedCreature() || !GetAssignableCreatures().Contains(Creature)
		|| !SetCreatureHelp(IPDCreatureIdentityInterface::Execute_GetCreatureId(Creature), Creature->GetCharacterName(), GetCreatureBonus(Creature)))
	{
		return false;
	}

	SyncAssignedCreature();
	return true;
}

bool UMiningSiteComponent::ReleaseCreature()
{
	if (!HasAssignedCreature() || !SetCreatureHelp(FGuid(), FText::GetEmpty(), 0.0f))
	{
		return false;
	}

	SyncAssignedCreature();
	return true;
}

bool UMiningSiteComponent::SetCreatureHelp(const FGuid& CreatureId, const FText& CreatureName, const float Bonus)
{
	if (!IsTimingReady() || bTimingOperationInProgress || bUpgradeInProgress)
	{
		return false;
	}

	TGuardValue<bool> Guard(bTimingOperationInProgress, true);
	AccountElapsedTime(); // The new bonus must not count for time that has already passed.

	AssignedCreatureId = CreatureId;
	AssignedCreatureName = CreatureName;
	AssignedCreatureBonus = Bonus;
	GetOwner()->ForceNetUpdate();
	return true;
}

void UMiningSiteComponent::SyncAssignedCreature()
{
	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		const bool bAssigned = HasAssignedCreature() && IPDCreatureIdentityInterface::Execute_GetCreatureId(Creature) == AssignedCreatureId;
		if (bAssigned && !Creature->IsAlive())
		{
			ReleaseCreature();
			return;
		}

		if (bAssigned)
		{
			// After loading, the creature has forgotten its workplace; the site has not.
			Creature->SetWorkplace(GetOwner(), GetOwner()->GetActorTransform().TransformPosition(CreatureWorkSpot));
		}
		else if (Creature->GetWorkplace() == GetOwner())
		{
			Creature->SetWorkplace(nullptr, FVector::ZeroVector);
		}
	}
}
