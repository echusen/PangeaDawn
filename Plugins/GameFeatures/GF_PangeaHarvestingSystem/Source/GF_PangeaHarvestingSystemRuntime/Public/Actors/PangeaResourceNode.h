#pragma once

#include "CoreMinimal.h"
#include "Actors/PangeaHarvestable.h"

#include "PangeaResourceNode.generated.h"

class UStaticMeshComponent;

/** A small resource such as a berry bush or an ore vein. It shrinks away once harvested; APangeaResourceSpawner grows a new one elsewhere. */
UCLASS(Blueprintable)
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API APangeaResourceNode : public APangeaHarvestable
{
	GENERATED_BODY()

public:
	APangeaResourceNode();

protected:
	virtual void OnHarvested(APawn* Harvester) override;

	/** What the player sees. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Resource")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Seconds the harvested node takes to shrink away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Resource", meta = (ClampMin = "0.1", Units = "s"))
	float VanishSeconds = 0.6f;

private:
	void Shrink();

	FTimerHandle ShrinkTimer;
	FVector FullScale = FVector::OneVector;
	double VanishStartTime = 0.0;
};
