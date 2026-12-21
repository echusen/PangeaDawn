#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interfaces/ACFInteractableInterface.h"
#include "PangeaTrackTrail.generated.h"

class APawn;
class UPangeaTrackEmitterComponent;
class UPrimitiveComponent;
class USphereComponent;
class USplineComponent;
class UStaticMeshComponent;
struct FHitResult;

/**
 * A dung heap and the fixed trail its creature left, for story tracking (board S3.2, note n_882057).
 *
 * Interacting with the heap shows the trail for a while, without aiming or crouching. The higher the tracking
 * proficiency, the longer it stays; at SelfSufficientProficiency the normal hunting sense shows it and the heap is no
 * longer needed. The heap can be used again whenever the tracks fade.
 *
 * The trail follows a spline instead of a live creature, so it never expires and needs no creature in the level.
 */
UCLASS(Blueprintable)
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API APangeaTrackTrail : public AActor, public IACFInteractableInterface
{
	GENERATED_BODY()

public:
	APangeaTrackTrail();

	// IACFInteractableInterface
	virtual void OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType) override;
	virtual void OnLocalInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType) override;
	virtual FText GetInteractableName_Implementation() override;

	/** Seconds the trail stays visible after using the heap, for the given proficiency. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Trail")
	float GetRevealSeconds(int32 Proficiency) const;

	/** Lays the footprints along the spline, snapped to the ground that is loaded now. */
	void BuildTracks();

	const UPangeaTrackEmitterComponent* GetTrackEmitter() const;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** The dung heap. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<UStaticMeshComponent> DungMesh;

	/** Overlap volume the player's ACF interaction sphere detects. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<USphereComponent> InteractionVolume;

	/** Path of the creature, from the heap to where the trail ends. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<USplineComponent> Trail;

	/** Holds the footprints for the hunter sense. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<UPangeaTrackEmitterComponent> TrackEmitter;

	/** Sits halfway along the trail (NN0129, NN0131). Reaching it completes HalfwayObjective. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<USphereComponent> HalfwayVolume;

	/** Interaction prompt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	FText Prompt;

	/** Distance between two footprints. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Trail", meta = (ClampMin = "50.0", Units = "cm"))
	float TrackSpacing = 150.0f;

	/** Seconds the trail stays visible for a player with no tracking proficiency. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Trail", meta = (ClampMin = "1.0", Units = "s"))
	float BaseRevealSeconds = 15.0f;

	/** Seconds added per point of proficiency. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Trail", meta = (ClampMin = "0.0", Units = "s"))
	float RevealSecondsPerProficiency = 10.0f;

	/** Proficiency from which the hunting sense shows the trail without using the heap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Trail", meta = (ClampMin = "1"))
	int32 SelfSufficientProficiency = 5;

	/** World-state counter that holds the player's tracking proficiency. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Trail", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag ProficiencyKey;

	/** Quest objective completed by using the heap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Quest", meta = (Categories = "Quest"))
	FGameplayTag InspectObjective;

	/** Quest objective completed by reaching the halfway point. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Quest", meta = (Categories = "Quest"))
	FGameplayTag HalfwayObjective;

	/** World-state flag set to 1 when the player reaches the halfway point crouched and to 0 otherwise (NN0133, NN0134). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Quest", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag StealthFlag;

private:
	UFUNCTION()
	void HandleHalfwayReached(UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleWorldStateChanged(FGameplayTag Key, int32 NewValue);

	int32 GetProficiency() const;
	void RefreshHeapRequirement();
};
