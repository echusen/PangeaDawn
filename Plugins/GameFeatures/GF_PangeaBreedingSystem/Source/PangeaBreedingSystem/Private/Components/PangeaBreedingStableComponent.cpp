// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "Components/PangeaBreedingStableComponent.h"

#include "Actors/ACFCharacter.h"
#include "Actors/PangeaBreedingStableActor.h"
#include "Actors/PangeaEggActor.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Components/PangeaBreedableComponent.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Definitions/PangeaBreedingFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Helpers/PangeaBreedingLibrary.h"
#include "Game/ACFFunctionLibrary.h"
#include "GameFramework/Pawn.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Interfaces/PDDefinitionProviderInterface.h"
#include "Interfaces/PDTameableInterface.h"
#include "Items/PangeaEggItem.h"
#include "Objects/PangeaGeneticStrategy.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Settings/PangeaBreedingSettings.h"
#include "TimerManager.h"

UPangeaBreedingStableComponent::UPangeaBreedingStableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UPangeaBreedingStableComponent::BeginPlay()
{
	Super::BeginPlay();

	if (BreedingZone == nullptr)
	{
		if (APangeaBreedingStableActor* StableActor = Cast<APangeaBreedingStableActor>(GetOwner()))
		{
			BreedingZone = StableActor->BreedingZone;
		}
	}

	if (BreedingZone != nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("StableLogic bound to breeding zone: %s"), *BreedingZone->GetName());
		BreedingZone->OnComponentBeginOverlap.AddUniqueDynamic(this, &UPangeaBreedingStableComponent::OnOverlapBegin);
		BreedingZone->OnComponentEndOverlap.AddUniqueDynamic(this, &UPangeaBreedingStableComponent::OnOverlapEnd);
		RefreshContainedBreedables();

		const float StrollSeconds = GetDefault<UPangeaBreedingSettings>()->StrollSeconds;
		if (GetOwner()->HasAuthority() && StrollSeconds > 0.0f)
		{
			GetWorld()->GetTimerManager().SetTimer(StrollTimer, this, &UPangeaBreedingStableComponent::StrollInYard, StrollSeconds, true);
		}

		if (GetOwner()->HasAuthority())
		{
			const float ShelterSeconds = 0.5f;
			GetWorld()->GetTimerManager().SetTimer(ShelterTimer, this, &UPangeaBreedingStableComponent::ShelterResidents, ShelterSeconds, true);
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("StableLogic has no BreedingZone assigned!"));
	}
}

void UPangeaBreedingStableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(StrollTimer);
	GetWorld()->GetTimerManager().ClearTimer(ShelterTimer);
	Super::EndPlay(EndPlayReason);
}

void UPangeaBreedingStableComponent::OnOverlapBegin(UPrimitiveComponent* OverlappedComp,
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

void UPangeaBreedingStableComponent::OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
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

void UPangeaBreedingStableComponent::GetBreedablesByGender(TArray<UPangeaBreedableComponent*>& OutMales, TArray<UPangeaBreedableComponent*>& OutFemales) const
{
	OutMales.Reset();
	OutFemales.Reset();

	for (UPangeaBreedableComponent* Breedable : ContainedBreedables)
	{
		if (!CanBreedHere(Breedable) || UPangeaBreedingLibrary::GetBreedingFragmentFromBreedable(Breedable) == nullptr)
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

	UE_LOG(LogTemp, Verbose, TEXT("Stable GetBreedablesByGender: Males=%d, Females=%d"), OutMales.Num(), OutFemales.Num());
}

APangeaEggActor* UPangeaBreedingStableComponent::TryBreed(UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female)
{
	// Enforce the same rules for every caller, not just the UI. Egg initialization
	// is authority-only and must never be reached with invalid or stale parents.
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || !IsValid(Male) || !IsValid(Female) || Male == Female)
	{
		return nullptr;
	}

	RefreshContainedBreedables();

	if (!HasFreeSlot() || !CanBreedHere(Male) || !CanBreedHere(Female)
		|| Male->Gender != ECreatureGender::Male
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

void UPangeaBreedingStableComponent::RefreshContainedBreedables()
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

void UPangeaBreedingStableComponent::ApplyFertilityCooldowns(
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

APangeaEggActor* UPangeaBreedingStableComponent::SpawnEgg(UPangeaBreedableComponent* Male,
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

int32 UPangeaBreedingStableComponent::IncubateCarriedEggs(APawn* Carrier)
{
	UACFInventoryComponent* const Inventory = IsValid(Carrier) ? Carrier->FindComponentByClass<UACFInventoryComponent>() : nullptr;
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || Inventory == nullptr)
	{
		return 0;
	}

	int32 IncubatedCount = 0;
	bool bNoPlace = false;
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
			if (!HasFreeSlot())
			{
				bNoPlace = true;
				break;
			}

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
			FText::Format(
				NSLOCTEXT("PangeaBreeding", "EggsPlaced", "{0}|plural(one=The egg is,other=The eggs are) incubating in the stable."), IncubatedCount));
	}

	if (bNoPlace)
	{
		UPangeaProgressionLibrary::ShowNotification(
			Carrier, NSLOCTEXT("PangeaBreeding", "NoPlaceForEgg", "The stable is full. You keep the egg until there is a free place."));
	}

	return IncubatedCount;
}

APangeaEggActor* UPangeaBreedingStableComponent::SpawnIncubatingEgg(const FParentSnapshot& ParentA,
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
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const APangeaBreedingStableActor* const Stable = Cast<APangeaBreedingStableActor>(GetOwner());
	const FVector NestLocation = Stable != nullptr ? Stable->Nest->GetComponentLocation() : GetOwner()->GetActorLocation();
	const FVector SpawnLocation = NestLocation + FindFreeNestSpot(NestLocation);
	const ECreatureGender MissingGender = GetMissingGender(*CreatureDefinition);
	APangeaEggActor* const Egg = GetWorld()->SpawnActor<APangeaEggActor>(EggClassToSpawn, SpawnLocation, FRotator::ZeroRotator, Params);

	if (Egg != nullptr)
	{
		Egg->InitializeEgg(ParentA, ParentB, Strategy, CreatureDefinition);
		if (!Egg->IsInitialized())
		{
			Egg->Destroy();
			return nullptr;
		}

		if (MissingGender != ECreatureGender::Unspecified)
		{
			Egg->ChildGender = MissingGender;
		}
	}

	return Egg;
}

FVector UPangeaBreedingStableComponent::FindFreeNestSpot(const FVector& NestLocation) const
{
	// A ring, then the middle. shortcut: from the eighth egg on they overlap, add a second ring when a stable needs more.
	const int32 SpotsInRing = 6;
	const FVector Ring(48.0, 0.0, 0.0);
	const double EggSpace = 35.0;
	const TArray<APangeaEggActor*> Eggs = GetEggs();
	for (int32 Index = 0; Index < SpotsInRing; ++Index)
	{
		const FVector Spot = Ring.RotateAngleAxis(Index * 360.0 / SpotsInRing, FVector::ZAxisVector);
		const bool bTaken = Eggs.ContainsByPredicate(
			[&](const APangeaEggActor* const Egg) { return FVector::Dist2D(Egg->GetActorLocation(), NestLocation + Spot) < EggSpace; });
		if (!bTaken)
		{
			return Spot;
		}
	}

	return FVector::ZeroVector;
}

bool UPangeaBreedingStableComponent::IsReadyToBreed(const UPangeaBreedableComponent* Breedable)
{
	if (!IsValid(Breedable) || Breedable->GetOwner() == nullptr || Breedable->GetGrowth() < 1.0f)
	{
		return false;
	}

	const IPDTameableInterface* const Tameable =
		Cast<IPDTameableInterface>(Breedable->GetOwner()->FindComponentByInterface(UPDTameableInterface::StaticClass()));

	return Tameable != nullptr && Tameable->GetTameState() == ETameState::Tamed;
}

bool UPangeaBreedingStableComponent::CanBreedHere(const UPangeaBreedableComponent* Breedable) const
{
	const APDDinosaurBase* const Creature = IsReadyToBreed(Breedable) ? Cast<APDDinosaurBase>(Breedable->GetOwner()) : nullptr;
	return Creature != nullptr && Creature->IsAtStable() && Creature->IsAlive() && ContainedBreedables.Contains(Breedable);
}

int32 UPangeaBreedingStableComponent::GetUsedSlots() const
{
	// shortcut: every stable shares one herd and one level; give each creature its stable when the game gets a second one.
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	int32 Used = GetEggs().Num() + (Commander != nullptr ? Commander->GetHerd(true).Num() : 0);
	for (const UPangeaBreedableComponent* const Breedable : ContainedBreedables)
	{
		if (IsValid(Breedable) && Breedable->GetGrowth() < 1.0f)
		{
			++Used;
		}
	}

	return Used;
}

bool UPangeaBreedingStableComponent::HasFreeSlot() const
{
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	return Commander == nullptr || GetUsedSlots() < Commander->GetStableLevelRules().StableSlots;
}

bool UPangeaBreedingStableComponent::CanSendToStable(const APDDinosaurBase* Creature, FText& OutReason) const
{
	if (!IsValid(Creature) || !Creature->IsTamed() || Creature->IsAtStable())
	{
		return false;
	}

	if (!Creature->IsAlive())
	{
		OutReason = NSLOCTEXT("PangeaBreeding", "SendDown", "It is down. Rest at the camp first");
		return false;
	}

	if (Creature->IsPlayerControlled())
	{
		OutReason = NSLOCTEXT("PangeaBreeding", "SendRidden", "Get off it first");
		return false;
	}

	if (Creature->IsAtWork())
	{
		OutReason = NSLOCTEXT("PangeaBreeding", "SendWorking", "It works. Release it there first");
		return false;
	}

	if (Creature->IsFighting())
	{
		OutReason = NSLOCTEXT("PangeaBreeding", "SendFighting", "It is in a fight");
		return false;
	}

	if (!HasFreeSlot())
	{
		OutReason = NSLOCTEXT("PangeaBreeding", "SendFull", "No free place at the stable");
		return false;
	}

	return true;
}

bool UPangeaBreedingStableComponent::SendToStable(APDDinosaurBase* Creature, FText& OutReason)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || BreedingZone == nullptr || !CanSendToStable(Creature, OutReason))
	{
		return false;
	}

	const FVector Spot = FindYardSpot(*Creature);
	Creature->SetAtStable(true, Spot);

	// One that is close walks in through the gate. The rest would arrive long after the player has left.
	const double WalkingDistance = 3000.0;
	if (FVector::Dist2D(Creature->GetActorLocation(), Spot) > WalkingDistance)
	{
		const float PlaceRadius = 100.0f;
		Creature->PlaceAt(Spot, PlaceRadius);
	}

	return true;
}

FVector UPangeaBreedingStableComponent::FindYardSpot(const APDDinosaurBase& Creature) const
{
	const APangeaBreedingStableActor* const Stable = Cast<APangeaBreedingStableActor>(GetOwner());
	const double FenceGap = 400.0;
	const double NestGap = 350.0;
	const double CreatureGap = 550.0;
	const FVector Extent = BreedingZone->GetScaledBoxExtent();
	const FVector Free(FMath::Max(0.0, Extent.X - FenceGap), FMath::Max(0.0, Extent.Y - FenceGap), 0.0);
	const FTransform Zone(BreedingZone->GetComponentQuat(), BreedingZone->GetComponentLocation());

	FVector Spot = Zone.GetLocation();
	const int32 MaxAttempts = 30;
	for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
	{
		Spot = Zone.TransformPosition(FVector(FMath::FRandRange(-Free.X, Free.X), FMath::FRandRange(-Free.Y, Free.Y), 0.0));
		bool bFree = Stable == nullptr || FVector::Dist2D(Spot, Stable->Nest->GetComponentLocation()) > NestGap;
		for (const APDDinosaurBase* const Other : TActorRange<APDDinosaurBase>(GetWorld()))
		{
			bFree &= Other == &Creature || !Other->IsAtStable() || FVector::Dist2D(Spot, Other->GetStableSpot()) > CreatureGap;
		}

		if (bFree)
		{
			break;
		}
	}

	if (Stable != nullptr)
	{
		Stable->FindGround(Spot, Spot);
	}

	return Spot;
}

void UPangeaBreedingStableComponent::StrollInYard()
{
	TArray<APDDinosaurBase*> Idle;
	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		if (Creature->IsAtStable() && Creature->IsAlive() && !Creature->IsAtWork() && !Creature->IsFighting() && BreedingZone->IsOverlappingActor(Creature))
		{
			Idle.Add(Creature);
		}
	}

	if (!Idle.IsEmpty())
	{
		APDDinosaurBase* const Creature = Idle[FMath::RandHelper(Idle.Num())];
		Creature->SetAtStable(true, FindYardSpot(*Creature));
	}
}

bool UPangeaBreedingStableComponent::IsInYard(const FVector& Location) const
{
	if (BreedingZone == nullptr)
	{
		return false;
	}

	const FVector Local = BreedingZone->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Extent = BreedingZone->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y;
}

void UPangeaBreedingStableComponent::ShelterResidents()
{
	TArray<APDDinosaurBase*> Residents;
	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		if (Creature->IsAtStable() && Creature->IsAlive() && !Creature->IsAtWork() && IsInYard(Creature->GetActorLocation()))
		{
			Residents.Add(Creature);
		}
		else
		{
			Creature->SetSheltered(false);
		}
	}

	if (Residents.IsEmpty())
	{
		return;
	}

	// All tamed creatures are on the same team, so the first one can speak for the rest.
	const FGameplayTag Team = IACFEntityInterface::Execute_GetEntityCombatTeam(Residents[0]);
	AACFCharacter* Intruder = nullptr;
	for (AACFCharacter* const Character : TActorRange<AACFCharacter>(GetWorld()))
	{
		if (Character->IsAlive() && IsInYard(Character->GetActorLocation())
			&& UACFFunctionLibrary::AreEnemyTeams(this, Team, IACFEntityInterface::Execute_GetEntityCombatTeam(Character)))
		{
			Intruder = Character;
			break;
		}
	}

	for (APDDinosaurBase* const Resident : Residents)
	{
		Resident->SetSheltered(Intruder == nullptr);
		if (Intruder != nullptr)
		{
			Resident->DefendAgainst(*Intruder);
		}
	}
}

TArray<APangeaEggActor*> UPangeaBreedingStableComponent::GetEggs() const
{
	TArray<APangeaEggActor*> Eggs;
	if (BreedingZone == nullptr || GetWorld() == nullptr)
	{
		return Eggs;
	}

	// By place, not by owner: a loaded egg has no owner.
	const FBox Zone = FBox::BuildAABB(FVector::ZeroVector, BreedingZone->GetScaledBoxExtent());
	const FTransform ZoneTransform(BreedingZone->GetComponentQuat(), BreedingZone->GetComponentLocation());
	for (TActorIterator<APangeaEggActor> Egg(GetWorld()); Egg; ++Egg)
	{
		if (Egg->EggState == EPangeaEggState::Incubating && Zone.IsInsideOrOn(ZoneTransform.InverseTransformPosition(Egg->GetActorLocation())))
		{
			Eggs.Add(*Egg);
		}
	}

	return Eggs;
}

FText UPangeaBreedingStableComponent::GetStatusText() const
{
	const TArray<APangeaEggActor*> Eggs = GetEggs();
	if (!Eggs.IsEmpty())
	{
		float Remaining = Eggs[0]->GetIncubationRemaining();
		for (const APangeaEggActor* const Egg : Eggs)
		{
			Remaining = FMath::Min(Remaining, Egg->GetIncubationRemaining());
		}

		return FText::Format(NSLOCTEXT("PangeaBreeding", "StatusEgg", "Egg hatches in {0}"), FText::AsTimespan(FTimespan::FromSeconds(FMath::CeilToInt32(Remaining))));
	}

	float LargestGrowth = -1.0f;
	for (const UPangeaBreedableComponent* const Breedable : ContainedBreedables)
	{
		if (IsValid(Breedable) && Breedable->GetGrowth() < 1.0f)
		{
			LargestGrowth = FMath::Max(LargestGrowth, Breedable->GetGrowth());
		}
	}

	TArray<UPangeaBreedableComponent*> Males;
	TArray<UPangeaBreedableComponent*> Females;
	GetBreedablesByGender(Males, Females);
	const auto IsNotFertile = [](const UPangeaBreedableComponent* const Breedable) { return !IPDBreedableInterface::Execute_IsFertile(Breedable); };
	Males.RemoveAll(IsNotFertile);
	Females.RemoveAll(IsNotFertile);
	for (const UPangeaBreedableComponent* const Male : Males)
	{
		const FName Species = Male->BuildParentSnapshot().SpeciesID;
		if (Females.ContainsByPredicate([Species](const UPangeaBreedableComponent* const Female) { return Female->BuildParentSnapshot().SpeciesID == Species; }))
		{
			return NSLOCTEXT("PangeaBreeding", "StatusPair", "A pair is ready to breed");
		}
	}

	if (LargestGrowth >= 0.0f)
	{
		return FText::Format(NSLOCTEXT("PangeaBreeding", "StatusHatchling", "Hatchling {0} grown"), FText::AsPercent(LargestGrowth));
	}

	if (Males.Num() + Females.Num() > 0)
	{
		return NSLOCTEXT("PangeaBreeding", "StatusPartner", "Needs a partner to breed");
	}

	const int32 Residents = GetUsedSlots();
	return Residents > 0 ? FText::Format(NSLOCTEXT("PangeaBreeding", "StatusResidents", "{0} {0}|plural(one=creature lives,other=creatures live) here"), Residents)
						 : NSLOCTEXT("PangeaBreeding", "StatusEmpty", "Bring an egg or a creature");
}

ECreatureGender UPangeaBreedingStableComponent::GetMissingGender(const UPangeaCreatureDefinition& Species) const
{
	bool bHasMale = false;
	bool bHasFemale = false;
	const auto Count = [&bHasMale, &bHasFemale](const ECreatureGender Gender)
	{
		bHasMale |= Gender == ECreatureGender::Male;
		bHasFemale |= Gender == ECreatureGender::Female;
	};

	// Everywhere, not only in the stable: the player may be riding the first one.
	for (TActorIterator<APDDinosaurBase> Dinosaur(GetWorld()); Dinosaur; ++Dinosaur)
	{
		const UPangeaBreedableComponent* const Breedable = Dinosaur->FindComponentByClass<UPangeaBreedableComponent>();
		const UPangeaCreatureDefinition* const Definition = UPangeaBreedingLibrary::GetCreatureDefinitionFromActor(*Dinosaur);
		if (Breedable != nullptr && Definition != nullptr && Definition->SpeciesId == Species.SpeciesId
			&& (IsReadyToBreed(Breedable) || Breedable->GetGrowth() < 1.0f))
		{
			Count(Breedable->Gender);
		}
	}

	for (const APangeaEggActor* const Egg : GetEggs())
	{
		if (Egg->GetSpeciesID() == Species.SpeciesId)
		{
			Count(Egg->ChildGender);
		}
	}

	if (bHasMale == bHasFemale)
	{
		return ECreatureGender::Unspecified;
	}

	return bHasMale ? ECreatureGender::Female : ECreatureGender::Male;
}
