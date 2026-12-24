#pragma once

#include "CoreMinimal.h"
#include "ALSSavableInterface.h"
#include "Actors/PangeaHarvestable.h"

#include "PangeaHarvestableTree.generated.h"

class UStaticMeshComponent;

/**
 * A tree felled with an axe for timber (board N0076, N0077).
 *
 * Each hit wobbles the trunk. The harvesting hit topples it away from the woodcutter, and a drop spot (for example
 * fallen branches hiding colourful feathers, board n_240069) may appear where the crown lands. Hits and the fall are saved,
 * so a felled tree stays down after loading.
 */
UCLASS(Blueprintable)
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API APangeaHarvestableTree : public APangeaHarvestable, public IALSSavableInterface
{
	GENERATED_BODY()

public:
	APangeaHarvestableTree();

	// IALSSavableInterface
	virtual void OnLoaded_Implementation() override;
	virtual bool ShouldBeIgnored_Implementation() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PlayHitFeedback() override;
	virtual void OnHarvested(APawn* Harvester) override;

	/** The tree. The trunk pivots around the actor root, so place the actor at the base of the trunk. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TObjectPtr<UStaticMeshComponent> TreeMesh;

	/** Seconds the tree takes to fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.1", Units = "s"))
	float FallSeconds = 2.0f;

	/** Angle the trunk tips over to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "10.0", ClampMax = "100.0", Units = "deg"))
	float FallAngle = 85.0f;

	/** Seconds the fallen tree stays before it disappears. 0 keeps it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.0", Units = "s"))
	float LingerSeconds = 30.0f;

	/** How far the trunk sways on a hit that does not fell it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.0", ClampMax = "15.0", Units = "deg"))
	float WobbleAngle = 2.5f;

	/** Seconds one hit wobble lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.05", Units = "s"))
	float WobbleSeconds = 0.5f;

	/** Actor spawned where the crown lands, for example fallen branches to inspect for feathers. Empty spawns nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TSubclassOf<AActor> DropSpotClass;

	/** Chance from 0 to 1 that the drop spot appears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropSpotChance = 1.0f;

	/** Distance from the trunk, along the fall direction, where the drop spot appears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.0", Units = "cm"))
	float DropSpotDistance = 400.0f;

private:
	UFUNCTION()
	void OnRep_FallDirection();

	void StartFalling();
	void UpdateFall();
	void FinishFall();
	void SetTiltAngle(float Degrees);
	void HideFelledTree();
	void UpdateWobble();

	/** Horizontal direction the tree falls in; zero while it stands. Replicated so every client plays the fall. */
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_FallDirection)
	FVector_NetQuantizeNormal FallDirection = FVector::ZeroVector;

	FTimerHandle FallTimer;
	FTimerHandle WobbleTimer;
	FTimerHandle LingerTimer;
	FQuat StandingRotation = FQuat::Identity;
	FVector WobbleAxis = FVector::ForwardVector;
	double FallStartTime = 0.0;
	double WobbleStartTime = 0.0;
	bool bFalling = false;
};
