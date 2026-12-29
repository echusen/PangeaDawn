#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/ACFInteractableInterface.h"

#include "PangeaHarvestable.generated.h"

class APawn;
class UACFInteractableComponent;
class UACFInventoryComponent;
class UAMSMapMarkerComponent;
class UAQSQuestTargetComponent;
class UPangeaHarvestableDefinition;
class USphereComponent;

/**
 * A resource node harvested with repeated swings of a tool (trees first, bushes later).
 *
 * Each ACF interaction is one swing: the interactable's montage override plays and, at the montage's hit point, ACF calls
 * OnInteractedByPawn, which registers one hit. After the definition's SwingsToHarvest hits the yield goes into the
 * harvester's inventory and the node stops being interactable. Progress never resets when the harvester walks away.
 * UPangeaHarvesterComponent repeats the swing while the interact key is held.
 */
UCLASS(Blueprintable)
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API APangeaHarvestable : public AActor, public IACFInteractableInterface
{
	GENERATED_BODY()

public:
	APangeaHarvestable();

	/** True once enough hits have landed to harvest the resource. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	bool IsHarvested() const;

	/** Hits still needed before the resource is harvested. 0 once harvested or without a definition. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	int32 GetSwingsRemaining() const;

	/** Share of the hits that landed, from 0 (untouched) to 1 (harvested). */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	float GetHarvestProgress() const;

	/** Share of the work one hit does, from 0 to 1. */
	float GetProgressPerSwing() const;

	/** True when Pawn carries the tool the definition asks for (or when no tool is required). */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	bool HasRequiredTool(const APawn* Pawn) const;

	/**
	 * Lands one hit, for example from an NPC woodcutter that does not use ACF interaction. Server only.
	 * Harvester receives the yield and may be null (no yield, no message). Returns true when this hit harvested the node.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Harvesting")
	bool RegisterHit(APawn* Harvester);

	// IACFInteractableInterface
	virtual void OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType) override;
	virtual void OnInteractableRegisteredByPawn_Implementation(APawn* Pawn) override;
	virtual FText GetInteractableName_Implementation() override;
	virtual bool CanBeInteracted_Implementation(APawn* Pawn) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Plays the hit sound and effect. Runs on the server and every client for each hit. */
	virtual void PlayHitFeedback();

	/** Called on the server after the hit that harvests the node; Harvester may be null. */
	virtual void OnHarvested(APawn* Harvester);

	/** Scene root; place the actor at the base of the resource. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Harvesting")
	TObjectPtr<USceneComponent> Root;

	/** Overlap volume the player's ACF interaction sphere detects. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Harvesting")
	TObjectPtr<USphereComponent> InteractionVolume;

	/** ACF interaction settings: prompt name, the Actions.Interact tag and the swing montage override. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Harvesting")
	TObjectPtr<UACFInteractableComponent> Interactable;

	/** Quest target, so objectives can point at the node (Target Tag, for example Location.FellableTree). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Harvesting")
	TObjectPtr<UAQSQuestTargetComponent> QuestTarget;

	/** Compass and world pin, shown by ACF's quest marker manager while a tracked objective targets the node. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Harvesting")
	TObjectPtr<UAMSMapMarkerComponent> QuestMarker;

	/** What this node is: tool, swings, yield and hit feedback. Required. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Harvesting")
	TObjectPtr<UPangeaHarvestableDefinition> Definition;

	/** Turns off interaction and removes the quest target and marker. */
	void StopBeingHarvestable();

private:
	UFUNCTION()
	void OnRep_HitsTaken();

	void GrantYield(APawn& Harvester) const;

	static UACFInventoryComponent* FindInventory(const APawn* Pawn);
	static void ShowMessage(const APawn& Pawn, const FText& Message);

	/** Hits landed so far. Replicated so every client plays the hit feedback. Saved by the classes that ACF saves. */
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_HitsTaken)
	int32 HitsTaken = 0;

	bool bStoppedBeingHarvestable = false;
};
