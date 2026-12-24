// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "Components/PangeaBreedingFarmComponent.h"

#include "Actors/PangeaBreedingFarmActor.h"
#include "Actors/PangeaEggActor.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PangeaBreedableComponent.h"
#include "Definitions/PangeaBreedingFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Helpers/PangeaBreedingLibrary.h"
#include "GameFramework/Pawn.h"
#include "Interfaces/PDDefinitionProviderInterface.h"
#include "Items/PangeaEggItem.h"
#include "Objects/PangeaGeneticStrategy.h"
#include "Progression/PangeaProgressionLibrary.h"

UPangeaBreedingFarmComponent::UPangeaBreedingFarmComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UPangeaBreedingFarmComponent::BeginPlay()
{
	Super::BeginPlay();

	if (BreedingZone == nullptr)
	{
		if (APangeaBreedingFarmActor* FarmActor = Cast<APangeaBreedingFarmActor>(GetOwner()))
		{
			BreedingZone = FarmActor->BreedingZone;
		}
	}

	if (BreedingZone != nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("FarmLogic bound to breeding zone: %s"), *BreedingZone->GetName());
		BreedingZone->OnComponentBeginOverlap.AddUniqueDynamic(this, &UPangeaBreedingFarmComponent::OnOverlapBegin);
		BreedingZone->OnComponentEndOverlap.AddUniqueDynamic(this, &UPangeaBreedingFarmComponent::OnOverlapEnd);
		RefreshContainedBreedables();
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("FarmLogic has no BreedingZone assigned!"));
	}
}

void UPangeaBreedingFarmComponent::OnOverlapBegin(UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!IsValid(OtherActor) || OtherActor == GetOwner())
	{
		return;
	}

	if (UPangeaBreedableComponent* Breedable = OtherActor->FindComponentByClass<UPangeaBreedableComponent>())
	{
		if (!ContainedBreedables.Contains(Breedable))
		{
			ContainedBreedables.Add(Breedable);
		}
	}
}

void UPangeaBreedingFarmComponent::OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!IsValid(OtherActor) || (BreedingZone != nullptr && BreedingZone->IsOverlappingActor(OtherActor)))
	{
		return;
	}

	if (UPangeaBreedableComponent* Breedable = OtherActor->FindComponentByClass<UPangeaBreedableComponent>())
	{
		ContainedBreedables.Remove(Breedable);
	}
}

void UPangeaBreedingFarmComponent::GetBreedablesByGender(TArray<UPangeaBreedableComponent*>& OutMales, TArray<UPangeaBreedableComponent*>& OutFemales) const
{
	OutMales.Reset();
	OutFemales.Reset();

	for (UPangeaBreedableComponent* Breedable : ContainedBreedables)
	{
		if (!IsValid(Breedable) || UPangeaBreedingLibrary::GetBreedingFragmentFromBreedable(Breedable) == nullptr)
		{
			continue;
		}

		switch (Breedable->Gender)
		{
			case ECreatureGender::Male:
				OutMales.Add(Breedable);
				break;
			case ECreatureGender::Female:
				OutFemales.Add(Breedable);
				break;
			default:
				break;
		}
	}

	UE_LOG(LogTemp, Verbose, TEXT("Farm GetBreedablesByGender: Males=%d, Females=%d"), OutMales.Num(), OutFemales.Num());
}

APangeaEggActor* UPangeaBreedingFarmComponent::TryBreed(UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female)
{
	// Enforce the same rules for every caller, not just the UI. Egg initialization
	// is authority-only and must never be reached with invalid or stale parents.
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || !IsValid(Male) || !IsValid(Female) || Male == Female)
	{
		return nullptr;
	}

	RefreshContainedBreedables();

	if (!ContainedBreedables.Contains(Male) || !ContainedBreedables.Contains(Female) || Male->Gender != ECreatureGender::Male
		|| Female->Gender != ECreatureGender::Female || !IPDBreedableInterface::Execute_IsFertile(Male) || !IPDBreedableInterface::Execute_IsFertile(Female))
	{
		return nullptr;
	}

	const FParentSnapshot MaleSnapshot = Male->BuildParentSnapshot();
	const FParentSnapshot FemaleSnapshot = Female->BuildParentSnapshot();
	if (MaleSnapshot.SpeciesID.IsNone() || MaleSnapshot.SpeciesID != FemaleSnapshot.SpeciesID || !MaleSnapshot.CreatureId.IsValid()
		|| !FemaleSnapshot.CreatureId.IsValid() || MaleSnapshot.CreatureId == FemaleSnapshot.CreatureId)
	{
		return nullptr;
	}

	UPangeaCreatureDefinition* const CreatureDefinition = UPangeaBreedingLibrary::GetCreatureDefinitionFromBreedable(Female);
	const UPangeaBreedingFragment* const BreedingFragment = UPangeaBreedingLibrary::GetBreedingFragmentFromBreedable(Female);

	if (CreatureDefinition == nullptr || BreedingFragment == nullptr)
	{
		return nullptr;
	}

	APangeaEggActor* const Egg = SpawnEgg(Male, Female, CreatureDefinition, BreedingFragment);
	if (Egg == nullptr)
	{
		return nullptr;
	}

	ApplyFertilityCooldowns(Male, Female, BreedingFragment);
	OnEggSpawned.Broadcast(Egg);

	UE_LOG(LogTemp, Log, TEXT("Breeding successful - Egg spawned for species: %s"), *CreatureDefinition->SpeciesId.ToString());
	return Egg;
}

void UPangeaBreedingFarmComponent::RefreshContainedBreedables()
{
	if (BreedingZone == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("RefreshContainedBreedables - no valid collision component on %s"), *GetNameSafe(GetOwner()));
		return;
	}

	TArray<AActor*> OverlappingActors;
	BreedingZone->GetOverlappingActors(OverlappingActors, AActor::StaticClass());

	int32 AddedCount = 0;

	ContainedBreedables.RemoveAll(
		[&OverlappingActors](const UPangeaBreedableComponent* Breedable) { return !IsValid(Breedable) || !OverlappingActors.Contains(Breedable->GetOwner()); });

	for (AActor* Actor : OverlappingActors)
	{
		if (Actor == nullptr || Actor == GetOwner())
		{
			continue;
		}

		if (UPangeaBreedableComponent* Breedable = Actor->FindComponentByClass<UPangeaBreedableComponent>())
		{
			if (!ContainedBreedables.Contains(Breedable))
			{
				ContainedBreedables.Add(Breedable);
				AddedCount++;
			}
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("RefreshContainedBreedables - found %d breedables inside %s"), AddedCount, *GetOwner()->GetName());
}

void UPangeaBreedingFarmComponent::ApplyFertilityCooldowns(
	UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female, const UPangeaBreedingFragment* BreedingFragment)
{
	const float Cooldown = BreedingFragment->Fertility.FertilityCooldownSeconds;
	const bool bAffectsBoth = BreedingFragment->Fertility.bAffectsBothParents;

	if (Female != nullptr)
	{
		Female->StartFertilityCooldown(Cooldown);
	}

	if (Male != nullptr && bAffectsBoth)
	{
		Male->StartFertilityCooldown(Cooldown);
	}
}

APangeaEggActor* UPangeaBreedingFarmComponent::SpawnEgg(UPangeaBreedableComponent* Male,
	UPangeaBreedableComponent* Female,
	UPangeaCreatureDefinition* CreatureDefinition,
	const UPangeaBreedingFragment* BreedingFragment)
{
	UPangeaGeneticStrategy* const StrategyToUse = UPangeaBreedingLibrary::CreateGeneticStrategy(this, Female, GeneticStrategy);
	if (StrategyToUse == nullptr)
	{
		return nullptr;
	}

	return SpawnIncubatingEgg(Male->BuildParentSnapshot(), Female->BuildParentSnapshot(), StrategyToUse, CreatureDefinition, BreedingFragment);
}

int32 UPangeaBreedingFarmComponent::IncubateCarriedEggs(APawn* Carrier)
{
	UACFInventoryComponent* const Inventory = IsValid(Carrier) ? Carrier->FindComponentByClass<UACFInventoryComponent>() : nullptr;
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || Inventory == nullptr)
	{
		return 0;
	}

	int32 IncubatedCount = 0;
	const TArray<FInventoryItem> CarriedItems = Inventory->GetInventory();
	for (const FInventoryItem& Item : CarriedItems)
	{
		if (!Item.ItemClass || !Item.ItemClass->IsChildOf<UPangeaEggItem>())
		{
			continue;
		}

		const UPangeaEggItem* const EggItem = Item.ItemClass->GetDefaultObject<UPangeaEggItem>();
		UPangeaCreatureDefinition* const Definition = EggItem->CreatureDefinition;
		const UPangeaBreedingFragment* const Fragment = Definition != nullptr ? Definition->GetFragment<UPangeaBreedingFragment>() : nullptr;
		if (Fragment == nullptr)
		{
			UE_LOG(LogTemp, Warning, TEXT("Egg item %s has no creature definition with a breeding fragment."), *GetNameSafe(Item.ItemClass));
			continue;
		}

		UPangeaGeneticStrategy* const Strategy =
			Fragment->GeneticStrategyClass ? NewObject<UPangeaGeneticStrategy>(this, Fragment->GeneticStrategyClass) : GeneticStrategy.Get();
		for (int32 Index = 0; Index < Item.Count; ++Index)
		{
			APangeaEggActor* const Egg =
				SpawnIncubatingEgg(EggItem->BuildWildParentSnapshot(), EggItem->BuildWildParentSnapshot(), Strategy, Definition, Fragment);
			if (Egg == nullptr)
			{
				break;
			}

			Inventory->RemoveItem(Item, 1);
			++IncubatedCount;
			OnEggSpawned.Broadcast(Egg);
		}
	}

	if (IncubatedCount > 0)
	{
		UPangeaProgressionLibrary::ShowNotification(Carrier,
			FText::Format(NSLOCTEXT("PangeaBreeding", "EggsPlaced", "{0}|plural(one=The egg is,other=The eggs are) incubating in the farm."), IncubatedCount));
	}

	return IncubatedCount;
}

APangeaEggActor* UPangeaBreedingFarmComponent::SpawnIncubatingEgg(const FParentSnapshot& ParentA,
	const FParentSnapshot& ParentB,
	UPangeaGeneticStrategy* Strategy,
	UPangeaCreatureDefinition* CreatureDefinition,
	const UPangeaBreedingFragment* BreedingFragment)
{
	const TSubclassOf<APangeaEggActor> EggClassToSpawn =
		BreedingFragment != nullptr && BreedingFragment->EggActorClass ? BreedingFragment->EggActorClass : EggClass;
	if (!EggClassToSpawn || GetOwner() == nullptr)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.Owner = GetOwner();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// Spread the eggs so several can incubate side by side.
	const FVector2D Offset = FMath::RandPointInCircle(200.0f);
	const FVector SpawnLocation = GetOwner()->GetActorLocation() + FVector(Offset, 0.0);
	APangeaEggActor* const Egg = GetWorld()->SpawnActor<APangeaEggActor>(EggClassToSpawn, SpawnLocation, FRotator::ZeroRotator, Params);

	if (Egg != nullptr)
	{
		Egg->InitializeEgg(ParentA, ParentB, Strategy, CreatureDefinition);
		if (!Egg->IsInitialized())
		{
			Egg->Destroy();
			return nullptr;
		}
	}

	return Egg;
}
