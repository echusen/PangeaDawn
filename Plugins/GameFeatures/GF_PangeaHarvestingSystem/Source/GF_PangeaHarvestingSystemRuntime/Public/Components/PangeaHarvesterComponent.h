#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "PangeaHarvesterComponent.generated.h"

class APangeaHarvestable;
class UACFInteractionComponent;
class UInputAction;

/**
 * Lets a player keep harvesting by holding the interact key.
 *
 * ACF's interact input fires once per press and plays one swing. This component, added to player pawns by the
 * GF_PangeaHarvestingSystem feature, watches the local player's interaction: when a swing on a harvestable ends while
 * the interact key is still held and the same node is still in focus, it starts the next swing.
 */
UCLASS(ClassGroup = (Pangea), meta = (BlueprintSpawnableComponent))
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API UPangeaHarvesterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaHarvesterComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** True while the local player works on a harvestable. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	bool IsHarvesting() const;

	/** How much of the current harvestable's work is done, from 0 to 1. Moves smoothly between hits, for a cast bar. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	float GetHarvestProgress() const
	{
		return DisplayedProgress;
	}

protected:
	virtual void BeginPlay() override;

	/** Input action that triggers ACF interaction; holding it repeats harvesting swings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Harvesting")
	TSoftObjectPtr<UInputAction> InteractAction;

private:
	bool IsInteractHeld(const APawn& Pawn) const;
	void UpdateProgress(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LoadedInteractAction;

	TWeakObjectPtr<UACFInteractionComponent> Interaction;

	/** Harvestable the current swing is aimed at; set while ACF reports the interaction as running. */
	TWeakObjectPtr<APangeaHarvestable> SwingTarget;

	/** Harvestable the cast bar describes. Unlike SwingTarget it stays set between two swings. */
	TWeakObjectPtr<APangeaHarvestable> ProgressTarget;

	float DisplayedProgress = 0.0f;
};
