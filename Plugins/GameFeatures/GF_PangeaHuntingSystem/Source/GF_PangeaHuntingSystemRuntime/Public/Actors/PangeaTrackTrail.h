#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interfaces/ACFInteractableInterface.h"
#include "PangeaTrackTrail.generated.h"

class ACharacter;
class APDDinosaurBase;
class APlayerController;
class IPDTameableInterface;
class UACFItem;
class UADSWorldDialogue;
class UPangeaCreatureFleeComponent;
class UPangeaHunterSenseComponent;
class UPangeaTrackEmitterComponent;
class UPrimitiveComponent;
class USphereComponent;
class USplineComponent;
class UStaticMeshComponent;
struct FHitResult;

/**
 * A dung heap and the fixed trail its creature left, for story tracking (board Section 4.1, note n_882057).
 *
 * In hunting sense (crouching and aiming) the player scans the heap by holding the crosshair on it; the scan shows the
 * trail for a while. The higher the tracking proficiency, the longer it stays; at SelfSufficientProficiency the normal
 * hunting sense shows it and the heap is no longer needed. The heap can be scanned again whenever the tracks fade.
 *
 * The trail follows a spline instead of a live creature, so it never expires and needs no creature in the level.
 *
 * With a Creature set, the trail also runs the scene at its end. A crouched player can drop food there: the creature comes
 * for it and the tame attempt starts. A player who walks up upright, or fails the attempt, scares it away. It then waits at
 * the end of the next trail with the same EscapesKey, which is how a new perimeter appears. Taming it completes
 * TrailObjective. The loop lives here because a quest graph cannot go back to an earlier objective.
 */
UCLASS(Blueprintable)
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API APangeaTrackTrail : public AActor, public IACFInteractableInterface
{
	GENERATED_BODY()

public:
	APangeaTrackTrail();

	/** Seconds the trail stays visible after scanning the heap, for the given proficiency. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Trail")
	float GetRevealSeconds(int32 Proficiency) const;

	/** True while the player's proficiency is too low to see the trail without scanning the heap. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Trail")
	bool NeedsHeapScan() const;

	/** World point the hunting sense aims at to scan the heap. */
	FVector GetScanLocation() const;

	float GetScanDistance() const
	{
		return ScanDistance;
	}

	/** Local half of a finished heap scan: lays the footprints and shows them to this hunter. */
	void RevealTracksTo(UPangeaHunterSenseComponent& HunterSense);

	/** Server half of a finished heap scan: completes InspectObjective and trains Hunter. */
	void CompleteInspection(AActor* Hunter);

	/** Lays the footprints along the spline, snapped to the ground that is loaded now. */
	void BuildTracks();

	const UPangeaTrackEmitterComponent* GetTrackEmitter() const;

	/** True when the creature waits at trail Index of Count after it got away Escapes times. The trails take turns. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Story")
	static bool IsActivePerimeter(int32 Escapes, int32 Index, int32 Count);

	// IACFInteractableInterface
	virtual void OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType) override;
	virtual FText GetInteractableName_Implementation() override;
	virtual bool CanBeInteracted_Implementation(APawn* Pawn) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The dung heap. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<UStaticMeshComponent> DungMesh;

	/** Path of the creature, from the heap to where the trail ends. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<USplineComponent> Trail;

	/** Holds the footprints for the hunter sense. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<UPangeaTrackEmitterComponent> TrackEmitter;

	/** Sits halfway along the trail (NN0129). Reaching it plays SightedBark. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Trail")
	TObjectPtr<USphereComponent> HalfwayVolume;

	/** Where the player can drop the food. OnConstruction puts it BaitDistance before the end of the trail. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	TObjectPtr<USphereComponent> BaitVolume;

	/** The dropped food. Only for show: the tame attempt itself takes the item from the inventory. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	TObjectPtr<UStaticMeshComponent> BaitMesh;

	/** Farthest distance from the heap at which the hunting sense can scan it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Trail", meta = (ClampMin = "100.0", Units = "cm"))
	float ScanDistance = 1500.0f;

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

	/** Quest objective completed by scanning the heap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Quest", meta = (Categories = "Quest"))
	FGameplayTag InspectObjective;

	/** Quest objective completed by taming Creature. The scene runs while this one or InspectObjective is active. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Quest", meta = (Categories = "Quest"))
	FGameplayTag TrailObjective;

	/** World-state flag set to 1 when the player drops the food crouched and to 0 when they scare the creature (NN0133, NN0134). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Quest", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag StealthFlag;

	/** The wild creature that left the trail. Trails of the same story share it. Leave empty for a trail without a scene. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Hunting|Story")
	TObjectPtr<APDDinosaurBase> Creature;

	/** The creature hides in a container at the end of the trail until the player drops food or opens it (NN0152, NN0168). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	bool bCreatureHides = false;

	/** Distance along the trail from the food to the creature. Use 0 for a creature that hides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story", meta = (ClampMin = "0.0", Units = "cm"))
	float BaitDistance = 700.0f;

	/** An upright player this close scares a creature that does not hide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story", meta = (ClampMin = "0.0", Units = "cm"))
	float SpookDistance = 1500.0f;

	/** Item the player must carry to drop food. Use the item the creature's taming rules ask for. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	TSubclassOf<UACFItem> BaitItem;

	/** Prompt for a crouched player (NN0135, NN0152). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	FText BaitPrompt;

	/** Prompt for an upright player at a hiding place (NN0168). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	FText OpenPrompt;

	/** Said by the player at the halfway point (N0130). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	TObjectPtr<UADSWorldDialogue> SightedBark;

	/** Said by the player after scaring the creature (NN0138, NN0170). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	TObjectPtr<UADSWorldDialogue> SpookedBark;

	/** Said by the player after a failed attempt (NN0145, NN0161). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story")
	TObjectPtr<UADSWorldDialogue> FailedBark;

	/** Position of this trail among the trails that share EscapesKey, from 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story", meta = (ClampMin = "0"))
	int32 PerimeterIndex = 0;

	/** Number of trails that share EscapesKey. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story", meta = (ClampMin = "1"))
	int32 PerimeterCount = 1;

	/** World-state counter of how often the creature got away. It decides which trail is active, and it is saved. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag EscapesKey;

	/** Quest target of the objectives. The active trail moves it to its dung heap, so the map marker follows. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Hunting|Story")
	TObjectPtr<AActor> PerimeterMarker;

	/** Page opened after the tame, to show the stats of the new creature (NN0144, NN0160). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunting|Story", meta = (Categories = "UI.Widget"))
	FGameplayTag LogPageTag;

private:
	enum class EScene : uint8
	{
		None,
		Waiting,
		Baited,
		Escaping
	};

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

	/** Server only. Follows the quest and the player a few times per second and moves the scene on. */
	void UpdateStory();
	void SetPerimeterActive(bool bActive);
	void BeginScene();
	void EndScene();
	void UpdateBait(ACharacter& Player);
	void FinishStory(bool bTrailObjective, ACharacter* Player);
	void Spook(ACharacter& Player);
	void Escape(AActor* Threat);
	void HandleTameAttemptEnded(bool bTamed);

	UFUNCTION()
	void HandleEscaped(UPangeaCreatureFleeComponent* FleeComponent);

	/** Stops the creature's own behavior, so it neither wanders off nor runs before the scene says so. */
	void SetCreatureHeld(bool bHeld) const;
	void SetCreatureHidden(bool bNewHidden) const;

	/** ACF keeps showing the old prompt while the best interactable stays the same actor. */
	void RefreshPrompt(const ACharacter& Player);
	void PlayBark(UADSWorldDialogue* Bark) const;

	IPDTameableInterface* GetTameable() const;
	ACharacter* GetPlayer() const;

	EScene Scene = EScene::None;
	FTimerHandle StoryTimer;
	double ApproachDeadline = 0.0;
	bool bApproaching = false;
	bool bSighted = false;
	bool bPromptCrouched = false;

	/** The heap teaches something only once. */
	bool bInspected = false;
};
