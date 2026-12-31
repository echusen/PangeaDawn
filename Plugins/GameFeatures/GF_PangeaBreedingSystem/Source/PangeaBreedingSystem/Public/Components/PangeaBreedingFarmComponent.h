// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interfaces/PangeaFarmInterface.h"
#include "Types/BreedingTypes.h"
#include "PangeaBreedingFarmComponent.generated.h"

class APangeaEggActor;
class APawn;
class APDDinosaurBase;
class UBoxComponent;
class UPangeaBreedableComponent;
class UPangeaBreedingFragment;
class UPangeaCreatureDefinition;
class UPangeaGeneticStrategy;
struct FParentSnapshot;

/** Broadcast on the server when a breeding attempt in the farm produced an egg. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEggSpawned, APangeaEggActor*, Egg);

/**
 * Breeding logic of a farm: tracks the breedable creatures inside its zone, validates parent pairs
 * and spawns the egg on the server.
 */
UCLASS(ClassGroup = (Breeding), meta = (BlueprintSpawnableComponent))
class PANGEABREEDINGSYSTEM_API UPangeaBreedingFarmComponent : public UActorComponent, public IPangeaFarmInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UPangeaBreedingFarmComponent();

	/** Overlap volume that defines which creatures are inside the farm. Taken from the owning farm actor when unset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Breeding|References")
	TObjectPtr<UBoxComponent> BreedingZone;

	/** List of breedables currently inside the farm zone */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Breeding|Farm")
	TArray<UPangeaBreedableComponent*> ContainedBreedables;

	/** The genetic mixing logic */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadWrite, Category = "Breeding|Farm")
	TObjectPtr<UPangeaGeneticStrategy> GeneticStrategy;

	/** Default egg class */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Breeding|Farm")
	TSubclassOf<APangeaEggActor> EggClass;

	/** Fired when an egg is spawned */
	UPROPERTY(BlueprintAssignable, Category = "Breeding|Farm")
	FOnEggSpawned OnEggSpawned;

	/** Returns the breedables currently tracked inside the farm zone. */
	UFUNCTION(BlueprintCallable, Category = "Breeding|Farm")
	TArray<UPangeaBreedableComponent*> GetContainedBreedables() const
	{
		return ContainedBreedables;
	}

	/** Splits the grown creatures that live here and have a breeding configuration into males and females. */
	UFUNCTION(BlueprintCallable, Category = "Breeding|Farm")
	void GetBreedablesByGender(TArray<UPangeaBreedableComponent*>& OutMales, TArray<UPangeaBreedableComponent*>& OutFemales) const;

	/** Server only. Spawns an egg for a fertile male and female of the same species inside the farm. Returns null when the pair is not valid. */
	UFUNCTION(BlueprintCallable, Category = "Breeding|Farm")
	APangeaEggActor* TryBreed(UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female);

	/**
	 * Server only. Puts every egg item in Carrier's inventory (UPangeaEggItem, for example stolen from a wild nest) into the
	 * farm, where it incubates and hatches. An item is removed only after its egg started incubating. Eggs that find no free
	 * place stay in the inventory. Returns how many incubate.
	 */
	UFUNCTION(BlueprintCallable, Category = "Breeding|Farm")
	int32 IncubateCarriedEggs(APawn* Carrier);

	/** True for a grown creature that belongs to the player. Wild visitors and hatchlings do not breed. */
	UFUNCTION(BlueprintPure, Category = "Breeding|Farm")
	static bool IsReadyToBreed(const UPangeaBreedableComponent* Breedable);

	/** True for a grown creature that lives at the farm and stands in it. One that only passes through with the player does not breed. */
	UFUNCTION(BlueprintPure, Category = "Breeding|Farm")
	bool CanBreedHere(const UPangeaBreedableComponent* Breedable) const;

	/** Places in use: creatures that live at the farm, hatchlings and eggs. The farm level sets how many there are. */
	UFUNCTION(BlueprintPure, Category = "Breeding|Farm")
	int32 GetUsedSlots() const;

	/** True while another creature or egg fits. */
	UFUNCTION(BlueprintPure, Category = "Breeding|Farm")
	bool HasFreeSlot() const;

	/** Checks whether SendToFarm would work. OutReason says why not. */
	UFUNCTION(BlueprintPure, Category = "Breeding|Farm")
	bool CanSendToFarm(const APDDinosaurBase* Creature, FText& OutReason) const;

	/** Moves a companion of the player into the yard, where it lives until the player takes it along. Returns false with a reason when it cannot. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Breeding|Farm")
	bool SendToFarm(APDDinosaurBase* Creature, FText& OutReason);

	/** True for a place inside the fence, at any height. */
	bool IsInYard(const FVector& Location) const;

	/** Eggs that incubate in this farm, also after loading a save. */
	UFUNCTION(BlueprintPure, Category = "Breeding|Farm")
	TArray<APangeaEggActor*> GetEggs() const;

	/** One line on what happens in the farm, for the sign at its gate: the next egg, a hatchling, a pair, or what the player can do. */
	UFUNCTION(BlueprintPure, Category = "Breeding|Farm")
	FText GetStatusText() const;

	/** Rebuilds the tracked breedables from the actors currently overlapping the farm zone. */
	UFUNCTION(BlueprintCallable, Category = "Breeding|Farm")
	void RefreshContainedBreedables();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	APangeaEggActor* SpawnEgg(UPangeaBreedableComponent* Male,
		UPangeaBreedableComponent* Female,
		UPangeaCreatureDefinition* CreatureDefinition,
		const UPangeaBreedingFragment* BreedingFragment);

	/** Spawns an egg near the farm's center and starts its incubation. Returns null, leaving nothing behind, when it cannot start. */
	APangeaEggActor* SpawnIncubatingEgg(const FParentSnapshot& ParentA,
		const FParentSnapshot& ParentB,
		UPangeaGeneticStrategy* Strategy,
		UPangeaCreatureDefinition* CreatureDefinition,
		const UPangeaBreedingFragment* BreedingFragment);

	/** Free ground in the yard, away from the fence, the nest and the spots of the other creatures. */
	FVector FindYardSpot(const APDDinosaurBase& Creature) const;

	/** Lets one creature of the farm walk to another place in the yard. */
	void StrollInYard();

	/** Tells the creatures of the farm whether the yard is safe. An enemy that got in is fought by all of them. */
	void ShelterResidents();

	FTimerHandle StrollTimer;
	FTimerHandle ShelterTimer;

	/** Offset from the middle of the nest where no egg lies yet. */
	FVector FindFreeNestSpot(const FVector& NestLocation) const;

	/**
	 * The sex that the player still needs for a pair of this species: the other one when all tame creatures, hatchlings and
	 * eggs have the same. Unspecified leaves it to chance.
	 */
	ECreatureGender GetMissingGender(const UPangeaCreatureDefinition& Species) const;

	static void ApplyFertilityCooldowns(UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female, const UPangeaBreedingFragment* BreedingFragment);
};
