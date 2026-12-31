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

TArray<APDDinosaurBase*> UPangeaCompanionCommandComponent::GetHerd(const bool bAtFarm) const
{
	// From the world instead of the list, which is up to half a second old: two creatures must not take the same place.
	TArray<APDDinosaurBase*> Result;
	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		if (Creature->IsTamed() && Creature->IsAtFarm() == bAtFarm)
		{
			Result.Add(Creature);
		}
	}

	return Result;
}

int32 UPangeaCompanionCommandComponent::GetFarmLevel() const
{
	return FMath::Clamp(FarmLevel, 1, FMath::Max(1, GetDefault<UPangeaCompanionSettings>()->FarmLevels.Num()));
}

FPangeaFarmLevel UPangeaCompanionCommandComponent::GetFarmLevelRules() const
{
	const TArray<FPangeaFarmLevel>& Levels = GetDefault<UPangeaCompanionSettings>()->FarmLevels;
	return Levels.IsEmpty() ? FPangeaFarmLevel() : Levels[GetFarmLevel() - 1];
}

const FPangeaFarmLevel* UPangeaCompanionCommandComponent::GetNextFarmLevel() const
{
	const TArray<FPangeaFarmLevel>& Levels = GetDefault<UPangeaCompanionSettings>()->FarmLevels;
	return Levels.IsValidIndex(GetFarmLevel()) ? &Levels[GetFarmLevel()] : nullptr;
}

bool UPangeaCompanionCommandComponent::HasFreeCompanionSlot() const
{
	return GetHerd(false).Num() < GetFarmLevelRules().CompanionSlots;
}

bool UPangeaCompanionCommandComponent::CanTakeAlong(const APDDinosaurBase* Creature, FText& OutReason) const
{
	if (!IsValid(Creature) || !Creature->IsAtFarm())
	{
		return false;
	}

	if (!Creature->IsAlive())
	{
		OutReason = NSLOCTEXT("PangeaCompanions", "FarmDown", "It is down. Rest at the camp first");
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

	Creature->SetAtFarm(false);
	RefreshCompanions(); // Obey now instead of at the next refresh.
	return true;
}

void UPangeaCompanionCommandComponent::KeepAtFarm(FCompanion& Companion, const AACFAIController& AIController) const
{
	APDDinosaurBase& Creature = *Companion.Creature;
	const double NearSpot = 500.0;
	if (AIController.IsInBattle() || FVector::Dist2D(Creature.GetActorLocation(), Creature.GetFarmSpot()) <= NearSpot)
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
	Creature.PlaceAt(Creature.GetFarmSpot(), PlaceRadius);
}

int32 UPangeaCompanionCommandComponent::CountCarried(const TSoftClassPtr<UACFItem>& Item) const
{
	const APawn* const Leader = GetLeader();
	const UACFInventoryComponent* const Inventory = Leader != nullptr ? Leader->FindComponentByClass<UACFInventoryComponent>() : nullptr;
	const TSubclassOf<UACFItem> ItemClass = Item.LoadSynchronous();
	return Inventory != nullptr && ItemClass != nullptr ? Inventory->GetTotalCountOfItemsByClass(ItemClass) : 0;
}

bool UPangeaCompanionCommandComponent::CanUpgradeFarm() const
{
	const FPangeaFarmLevel* const Next = GetNextFarmLevel();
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

bool UPangeaCompanionCommandComponent::UpgradeFarm()
{
	if (!GetOwner()->HasAuthority() || !CanUpgradeFarm())
	{
		return false;
	}

	TArray<FBaseItem> Cost;
	for (const TPair<TSoftClassPtr<UACFItem>, int32>& Item : GetNextFarmLevel()->Cost)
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

	FarmLevel = GetFarmLevel() + 1;
	const FPangeaFarmLevel Rules = GetFarmLevelRules();
	Notify(FText::Format(NSLOCTEXT("PangeaCompanions", "FarmUpgraded", "The farm is level {0}: {1} creatures fit there, {2} travel with you"),
		FText::AsNumber(FarmLevel),
		FText::AsNumber(Rules.FarmSlots),
		FText::AsNumber(Rules.CompanionSlots)));
	return true;
}

FText UPangeaCompanionCommandComponent::GetFarmUpgradeText() const
{
	const FPangeaFarmLevel* const Next = GetNextFarmLevel();
	if (Next == nullptr)
	{
		return NSLOCTEXT("PangeaCompanions", "FarmHighest", "This is the highest level.");
	}

	TArray<FText> Costs;
	for (const TPair<TSoftClassPtr<UACFItem>, int32>& Item : Next->Cost)
	{
		const UClass* const ItemClass = Item.Key.LoadSynchronous();
		if (ItemClass != nullptr)
		{
			Costs.Add(FText::Format(NSLOCTEXT("PangeaCompanions", "FarmCost", "{0} {1}/{2}"),
				ItemClass->GetDefaultObject<UACFItem>()->GetItemName(),
				FText::AsNumber(CountCarried(Item.Key)),
				FText::AsNumber(Item.Value)));
		}
	}

	return FText::Format(NSLOCTEXT("PangeaCompanions", "FarmNext", "Next level: {0} at the farm, {1} with you.   {2}"),
		FText::AsNumber(Next->FarmSlots),
		FText::AsNumber(Next->CompanionSlots),
		FText::Join(FText::FromString(TEXT("   ")), Costs));
}
