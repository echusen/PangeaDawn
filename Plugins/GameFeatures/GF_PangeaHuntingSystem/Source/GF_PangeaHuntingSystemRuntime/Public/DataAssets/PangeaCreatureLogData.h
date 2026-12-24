#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"

#include "PangeaCreatureLogData.generated.h"

class AACFCharacter;

/** What the creature log knows about one species, and the flag that remembers whether the player identified it. */
USTRUCT(BlueprintType)
struct GF_PANGEAHUNTINGSYSTEMRUNTIME_API FPangeaCreatureLogEntry
{
	GENERATED_BODY()

	/** Creatures of these classes, or children of them, belong to this entry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log")
	TArray<TSoftClassPtr<AACFCharacter>> CreatureClasses;

	/** World-state flag raised when the player identifies the species. It is saved with the game. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (Categories = "Pangea.WorldState.Identified"))
	FGameplayTag IdentifiedFlag;

	/** Name of the species. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log")
	FText Name;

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

/** Every species of the creature log, in the order the log shows them. */
UCLASS(BlueprintType)
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaCreatureLogData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Returns the entry Creature belongs to, or null when the log does not cover it. */
	const FPangeaCreatureLogEntry* FindEntry(const AActor& Creature) const;

	/** Species of the log. The first entry that matches a creature wins. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log")
	TArray<FPangeaCreatureLogEntry> Entries;
};
