#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/ACFInteractableInterface.h"
#include "PangeaFellableTree.generated.h"

class APawn;
class UACFInteractableComponent;
class UACFInventoryComponent;
class UACFItem;
class USphereComponent;
class UStaticMeshComponent;

/**
 * A tree the player fells with an axe for timber (board N0076, N0077).
 *
 * Without the required tool the tree offers no interaction and tells the player what is missing when they walk up to
 * it. With the tool, interacting plays the interactable component's montage (the fell animation, through ACF's
 * interact action), then the tree topples away from the player, the timber goes into the player's inventory, and a
 * drop spot (for example fallen branches hiding colourful feathers, board n_240069) may appear where it lands.
 */
UCLASS(Blueprintable)
class PANGEAQUESTS_API APangeaFellableTree : public AActor, public IACFInteractableInterface
{
	GENERATED_BODY()

public:
	APangeaFellableTree();

	/** True once the tree has been felled. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Tree")
	bool IsFelled() const;

	/** True when Pawn carries the tool this tree needs (or when no tool is required). */
	UFUNCTION(BlueprintPure, Category = "Pangea|Tree")
	bool HasRequiredTool(const APawn* Pawn) const;

	// IACFInteractableInterface
	virtual void OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType) override;
	virtual void OnInteractableRegisteredByPawn_Implementation(APawn* Pawn) override;
	virtual FText GetInteractableName_Implementation() override;
	virtual bool CanBeInteracted_Implementation(APawn* Pawn) override;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Scene root; the trunk pivots around it, so place the actor at the base of the trunk. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TObjectPtr<USceneComponent> Root;

	/** The tree. Falls over when felled. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TObjectPtr<UStaticMeshComponent> TreeMesh;

	/** Overlap volume the player's ACF interaction sphere detects. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TObjectPtr<USphereComponent> InteractionVolume;

	/** ACF interaction settings: prompt name, the Actions.Interact tag and the fell montage override. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TObjectPtr<UACFInteractableComponent> Interactable;

	/** Item the player must carry to fell the tree, for example the basic axe. Empty means no tool is needed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TSubclassOf<UACFItem> RequiredTool;

	/** Shown when the player walks up to the tree without the tool. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	FText MissingToolMessage;

	/** Item given when the tree is felled, for example wood. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	TSubclassOf<UACFItem> YieldItem;

	/** How many YieldItem the tree gives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "1"))
	int32 YieldCount = 1;

	/** Shown when the timber is added, for example "Timber acquired." (board N0077). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree")
	FText YieldMessage;

	/** Seconds the tree takes to fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.1", Units = "s"))
	float FallSeconds = 2.0f;

	/** Angle the trunk tips over to. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "10.0", ClampMax = "100.0", Units = "deg"))
	float FallAngle = 85.0f;

	/** Seconds the fallen tree stays before it disappears. 0 keeps it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Tree", meta = (ClampMin = "0.0", Units = "s"))
	float LingerSeconds = 30.0f;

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

	void Fell(APawn& Woodcutter);
	void StartFalling();
	void UpdateFall();
	void FinishFall();

	static UACFInventoryComponent* FindInventory(const APawn* Pawn);

	/** Horizontal direction the tree falls in; zero while it stands. Replicated so every client plays the fall. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_FallDirection)
	FVector_NetQuantizeNormal FallDirection = FVector::ZeroVector;

	FTimerHandle FallTimer;
	FQuat StandingRotation = FQuat::Identity;
	double FallStartTime = 0.0;
	bool bFelled = false;
};
