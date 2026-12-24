#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"

#include "PangeaHarvestableDefinition.generated.h"

class UACFItem;
class UNiagaraSystem;
class USoundBase;

/**
 * What one kind of harvestable resource is (an oak, a pine, later a berry bush): the tool it needs, how many swings it
 * takes and what it gives. Placed harvestables reference a definition so balancing happens in one asset, not per actor.
 */
UCLASS(BlueprintType)
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API UPangeaHarvestableDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Rolls how many YieldItem one harvest gives, between YieldMin and YieldMax inclusive. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	int32 RollYieldCount() const;

	/** Item the harvester must carry, for example the basic axe. Empty means no tool is needed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Tool")
	TSubclassOf<UACFItem> RequiredTool;

	/** Shown when the player walks up without the tool, for example "I need an axe to fell this tree." */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Tool")
	FText MissingToolMessage;

	/** Hits (one per interact swing) needed to harvest the resource. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting", meta = (ClampMin = "1"))
	int32 SwingsToHarvest = 3;

	/** Item added to the harvester's inventory when the resource is harvested, for example timber. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Yield")
	TSubclassOf<UACFItem> YieldItem;

	/** Fewest YieldItem one harvest gives. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Yield", meta = (ClampMin = "0"))
	int32 YieldMin = 1;

	/** Most YieldItem one harvest gives. Values below YieldMin are treated as YieldMin. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Yield", meta = (ClampMin = "0"))
	int32 YieldMax = 1;

	/** Experience the harvester gets when the resource is harvested. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Yield", meta = (ClampMin = "0"))
	int32 Experience = 5;

	/** Shown when the yield is added, for example "Timber acquired." (board N0077). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Yield")
	FText YieldMessage;

	/** Played at the harvestable on every hit. Optional. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Feedback")
	TObjectPtr<USoundBase> HitSound;

	/** Spawned at the harvestable on every hit, for example wood chips. Optional. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Feedback")
	TObjectPtr<UNiagaraSystem> HitEffect;

	/** Height above the actor origin where hit sound and effect play. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Harvesting|Feedback", meta = (Units = "cm"))
	float HitHeight = 100.0f;
};
