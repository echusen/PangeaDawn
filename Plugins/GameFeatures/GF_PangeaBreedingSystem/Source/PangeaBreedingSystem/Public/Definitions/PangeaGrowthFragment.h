#pragma once

#include "CoreMinimal.h"
#include "Definitions/PangeaDefinitionFragment.h"

#include "PangeaGrowthFragment.generated.h"

class UGameplayEffect;
class UPangeaCreatureDefinition;

/** Put on the definition of a hatchling: it starts small and weak, grows, and is replaced by AdultDefinition in the end. */
UCLASS(BlueprintType, EditInlineNew)
class PANGEABREEDINGSYSTEM_API UPangeaGrowthFragment : public UPangeaDefinitionFragment
{
	GENERATED_BODY()

public:
	/** What the hatchling becomes. It keeps the traits, colors, parents and inherited stats. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
	TObjectPtr<UPangeaCreatureDefinition> AdultDefinition;

	/**
	 * Adds what the adult inherited beyond its species' normal stats. Must be Infinite and add its values: the effect that
	 * the hatchling uses replaces the stats, and an adult could then gain nothing from its levels.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
	TSubclassOf<UGameplayEffect> AdultStatsEffect;

	/** Play time from hatching to adulthood. Time while the game is closed does not count. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "5.0", Units = "s"))
	float SecondsToGrowUp = 600.0f;

	/** Share of the inherited stats that a newborn has. It rises to all of them. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float BirthStatShare = 0.35f;

	/** Size just before it becomes an adult, relative to the newborn. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1.0"))
	float SizeWhenGrown = 2.6f;

	/** A creature that grew up with its owner is tame. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
	bool bTameWhenGrown = true;
};
