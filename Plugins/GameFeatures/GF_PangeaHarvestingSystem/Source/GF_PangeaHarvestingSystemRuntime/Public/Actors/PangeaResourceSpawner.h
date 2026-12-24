#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "PangeaResourceSpawner.generated.h"

class APangeaHarvestable;
class USphereComponent;

/**
 * Keeps an area stocked with resource nodes at random places. A harvested node is replaced after RespawnSeconds,
 * at a new place, so gathering stays a small search.
 */
UCLASS(Blueprintable)
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API APangeaResourceSpawner : public AActor
{
	GENERATED_BODY()

public:
	APangeaResourceSpawner();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Area the nodes grow in. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Resource")
	TObjectPtr<USphereComponent> Area;

	/** Nodes to choose from. Add a class twice to make it twice as common. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Resource")
	TArray<TSubclassOf<APangeaHarvestable>> NodeClasses;

	/** Nodes in the area at the same time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Resource", meta = (ClampMin = "1", ClampMax = "50"))
	int32 NodeCount = 5;

	/** Seconds until a harvested node is replaced. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Resource", meta = (ClampMin = "1.0", Units = "s"))
	float RespawnSeconds = 180.0f;

	/** Smallest distance between two nodes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Resource", meta = (ClampMin = "0.0", Units = "cm"))
	float MinSpacing = 400.0f;

private:
	UFUNCTION()
	void HandleNodeDestroyed(AActor* Node);

	void SpawnNode();
	void SpawnNodeAfter(float Seconds);
	bool FindFreePlace(FVector& OutLocation) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<APangeaHarvestable>> Nodes;
};
