#include "Components/PangeaCompanionCommandComponent.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"

#include "ACFAIController.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFCommandsManagerComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Items/ACFItem.h"

UPangeaCompanionCommandComponent* UPangeaCompanionCommandComponent::FindCommander(const UObject* WorldContext)
{
	// shortcut: companions belong to the first player; look the commander up by owner when the game goes online.
	const UWorld* const World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	const APlayerController* const Player = World != nullptr ? World->GetFirstPlayerController() : nullptr;
	return Player != nullptr ? Player->FindComponentByClass<UPangeaCompanionCommandComponent>() : nullptr;
}

TArray<APDDinosaurBase*> UPangeaCompanionCommandComponent::GetHerd(const bool bAtStable) const
{
	// From the world instead of the list, which is up to half a second old: two creatures must not take the same place.
	TArray<APDDinosaurBase*> Result;
	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		if (Creature->IsTamed() && Creature->IsAtStable() == bAtStable)
		{
			Result.Add(Creature);
		}
	}

	return Result;
}

int32 UPangeaCompanionCommandComponent::GetStableLevel() const
{
	return FMath::Clamp(StableLevel, 1, FMath::Max(1, GetDefault<UPangeaCompanionSettings>()->StableLevels.Num()));
}

FPangeaStableLevel UPangeaCompanionCommandComponent::GetStableLevelRules() const
{
	const TArray<FPangeaStableLevel>& Levels = GetDefault<UPangeaCompanionSettings>()->StableLevels;
	return Levels.IsEmpty() ? FPangeaStableLevel() : Levels[GetStableLevel() - 1];
}

const FPangeaStableLevel* UPangeaCompanionCommandComponent::GetNextStableLevel() const
{
	const TArray<FPangeaStableLevel>& Levels = GetDefault<UPangeaCompanionSettings>()->StableLevels;
	return Levels.IsValidIndex(GetStableLevel()) ? &Levels[GetStableLevel()] : nullptr;
}

bool UPangeaCompanionCommandComponent::HasFreeCompanionSlot() const
{
	return GetHerd(false).Num() < GetStableLevelRules().CompanionSlots;
}

bool UPangeaCompanionCommandComponent::CanTakeAlong(const APDDinosaurBase* Creature, FText& OutReason) const
{
	if (!IsValid(Creature) || !Creature->IsAtStable())
	{
		return false;
	}

	if (!Creature->IsAlive())
	{
		OutReason = NSLOCTEXT("PangeaCompanions", "StableDown", "It is down. Rest at the camp first");
		return false;
	}

	if (!HasFreeCompanionSlot())
	{
		OutReason = NSLOCTEXT("PangeaCompanions", "GroupFull", "No free place among your companions");
		return false;
	}

	return true;
}

bool UPangeaCompanionCommandComponent::TakeAlong(APDDinosaurBase* Creature, FText& OutReason)
{
	if (!GetOwner()->HasAuthority() || !CanTakeAlong(Creature, OutReason))
	{
		return false;
	}

	Creature->SetAtStable(false);
	RefreshCompanions(); // Obey now instead of at the next refresh.
	return true;
}

void UPangeaCompanionCommandComponent::KeepAtStable(FCompanion& Companion, const AACFAIController& AIController) const
{
	APDDinosaurBase& Creature = *Companion.Creature;
	const double NearSpot = 500.0;
	if (AIController.IsInBattle() || FVector::Dist2D(Creature.GetActorLocation(), Creature.GetStableSpot()) <= NearSpot)
	{
		Companion.IdleChecks = 0;
		return;
	}

	if (AIController.GetMoveStatus() != EPathFollowingStatus::Idle)
	{
		return;
	}

	const int32 ChecksBeforePlacing = 6;
	if (++Companion.IdleChecks < ChecksBeforePlacing)
	{
		Companion.Revision = INDEX_NONE; // The next refresh sends it on its way again.
		return;
	}

	Companion.IdleChecks = 0;
	const float PlaceRadius = 100.0f;
	Creature.PlaceAt(Creature.GetStableSpot(), PlaceRadius);
}

int32 UPangeaCompanionCommandComponent::CountCarried(const TSoftClassPtr<UACFItem>& Item) const
{
	const APawn* const Leader = GetLeader();
	const UACFInventoryComponent* const Inventory = Leader != nullptr ? Leader->FindComponentByClass<UACFInventoryComponent>() : nullptr;
	const TSubclassOf<UACFItem> ItemClass = Item.LoadSynchronous();
	return Inventory != nullptr && ItemClass != nullptr ? Inventory->GetTotalCountOfItemsByClass(ItemClass) : 0;
}

bool UPangeaCompanionCommandComponent::CanUpgradeStable() const
{
	const FPangeaStableLevel* const Next = GetNextStableLevel();
	if (Next == nullptr)
	{
		return false;
	}

	for (const TPair<TSoftClassPtr<UACFItem>, int32>& Item : Next->Cost)
	{
		if (CountCarried(Item.Key) < Item.Value)
		{
			return false;
		}
	}

	return true;
}

bool UPangeaCompanionCommandComponent::UpgradeStable()
{
	if (!GetOwner()->HasAuthority() || !CanUpgradeStable())
	{
		return false;
	}

	TArray<FBaseItem> Cost;
	for (const TPair<TSoftClassPtr<UACFItem>, int32>& Item : GetNextStableLevel()->Cost)
	{
		Cost.Emplace(Item.Key.LoadSynchronous(), Item.Value);
	}

	if (!Cost.IsEmpty())
	{
		UACFInventoryComponent* const Inventory = GetLeader()->FindComponentByClass<UACFInventoryComponent>();
		if (!Inventory->HasEnoughItemsOfType(Cost))
		{
			return false;
		}

		Inventory->ConsumeItems(Cost);
	}

	StableLevel = GetStableLevel() + 1;
	const FPangeaStableLevel Rules = GetStableLevelRules();
	Notify(FText::Format(NSLOCTEXT("PangeaCompanions", "StableUpgraded", "The stable is level {0}: {1} creatures fit there, {2} travel with you"),
		FText::AsNumber(StableLevel),
		FText::AsNumber(Rules.StableSlots),
		FText::AsNumber(Rules.CompanionSlots)));
	return true;
}

FText UPangeaCompanionCommandComponent::GetStableUpgradeText() const
{
	const FPangeaStableLevel* const Next = GetNextStableLevel();
	if (Next == nullptr)
	{
		return NSLOCTEXT("PangeaCompanions", "StableHighest", "This is the highest level.");
	}

	TArray<FText> Costs;
	for (const TPair<TSoftClassPtr<UACFItem>, int32>& Item : Next->Cost)
	{
		const UClass* const ItemClass = Item.Key.LoadSynchronous();
		if (ItemClass != nullptr)
		{
			Costs.Add(FText::Format(NSLOCTEXT("PangeaCompanions", "StableCost", "{0} {1}/{2}"),
				ItemClass->GetDefaultObject<UACFItem>()->GetItemName(),
				FText::AsNumber(CountCarried(Item.Key)),
				FText::AsNumber(Item.Value)));
		}
	}

	return FText::Format(NSLOCTEXT("PangeaCompanions", "StableNext", "Next level: {0} at the stable, {1} with you.   {2}"),
		FText::AsNumber(Next->StableSlots),
		FText::AsNumber(Next->CompanionSlots),
		FText::Join(FText::FromString(TEXT("   ")), Costs));
}
