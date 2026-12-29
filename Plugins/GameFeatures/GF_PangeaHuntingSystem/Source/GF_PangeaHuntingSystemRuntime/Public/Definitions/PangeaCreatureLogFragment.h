#pragma once

#include "CoreMinimal.h"
#include "Definitions/PangeaDefinitionFragment.h"
#include "GameplayTagContainer.h"

#include "PangeaCreatureLogFragment.generated.h"

/**
 * What the creature log says about a species, and the flag that remembers whether the player identified it. The name and
 * the picture come from the definition itself. Only the definition listed in the log needs it, not that of the young.
 */
UCLASS(BlueprintType, EditInlineNew, meta = (DisplayName = "Creature Log"))
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaCreatureLogFragment : public UPangeaDefinitionFragment
{
	GENERATED_BODY()

public:
	/** World-state flag raised when the player identifies the species. It is saved with the game. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (Categories = "Pangea.WorldState.Identified"))
	FGameplayTag IdentifiedFlag;

	/** One or two sentences about the species. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (MultiLine = "true"))
	FText Description;

	/** Practical facts, for example its temper, its strength and how to tame it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (MultiLine = "true"))
	FText Facts;

	/** Experience for identifying the species. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (ClampMin = "0"))
	int32 Experience = 40;
};
