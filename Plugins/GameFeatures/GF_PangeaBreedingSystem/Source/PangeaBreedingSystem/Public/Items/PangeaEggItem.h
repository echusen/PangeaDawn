// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Definitions/PangeaBreedingFragment.h"
#include "Items/ACFItem.h"
#include "Types/BreedingTypes.h"

#include "PangeaEggItem.generated.h"

class UPangeaCreatureDefinition;

/**
 * An egg carried in the ACF inventory, taken from a wild nest. A breeding stable turns it into an incubating egg.
 *
 * The wild parents are far away (or dead) by then, so the item class describes them: their species comes from
 * CreatureDefinition and their stats from WildParentStats, varied a little for each egg.
 */
UCLASS(Blueprintable)
class PANGEABREEDINGSYSTEM_API UPangeaEggItem : public UACFItem
{
	GENERATED_BODY()

public:
	UPangeaEggItem();

	/** Stands in for one wild parent when the egg is incubated: a fresh identity and stats around WildParentStats. */
	FParentSnapshot BuildWildParentSnapshot() const;

	/** Definition of the parents' species. It needs a breeding fragment, which names the hatchling and the egg actor. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Egg")
	TObjectPtr<UPangeaCreatureDefinition> CreatureDefinition;

	/** Stats of an average wild parent. List every stat the breeding fragment inherits; a missing stat is inherited as zero. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Egg")
	TArray<FPangeaInheritedStatValue> WildParentStats;

	/** Largest random difference from WildParentStats, as a fraction. 0.1 means 90% to 110%. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Egg", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float StatVariation = 0.1f;
};
