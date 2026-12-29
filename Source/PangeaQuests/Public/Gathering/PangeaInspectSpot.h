#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Interfaces/ACFInteractableInterface.h"
#include "PangeaInspectSpot.generated.h"

class APawn;
class UACFInteractableComponent;
class UACFItem;
class USphereComponent;
class UStaticMeshComponent;

/**
 * A spot the player can inspect once for a chance at an item, such as the branches of a felled tree that may hide
 * colourful feathers (board n_240069, n_459592, N0078).
 *
 * On success it gives the item, raises a world-state flag (HasColourfulFeathers, read by the Scared Woman's lure
 * crafting) and shows FoundMessage; otherwise it shows NothingFoundMessage. Either way the spot is used up.
 */
UCLASS(Blueprintable)
class PANGEAQUESTS_API APangeaInspectSpot : public AActor, public IACFInteractableInterface
{
	GENERATED_BODY()

public:
	APangeaInspectSpot();

	// IACFInteractableInterface
	virtual void OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType) override;
	virtual FText GetInteractableName_Implementation() override;
	virtual bool CanBeInteracted_Implementation(APawn* Pawn) override;

	/** Chance from 0 to 1 that Looter finds the item here. Every point of UPangeaAttributeSet::Looting is one more try. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Inspect")
	float GetFindChance(const APawn* Looter) const;

protected:
	/** Scene root. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect")
	TObjectPtr<USceneComponent> Root;

	/** What the player sees, for example a pile of branches. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Overlap volume the player's ACF interaction sphere detects. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect")
	TObjectPtr<USphereComponent> InteractionVolume;

	/** ACF interaction settings: prompt name, optional action tag and montage. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect")
	TObjectPtr<UACFInteractableComponent> Interactable;

	/** Item the spot may hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect")
	TSubclassOf<UACFItem> FoundItem;

	/** How many FoundItem the player gets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect", meta = (ClampMin = "1"))
	int32 FoundCount = 1;

	/** Chance from 0 to 1 to find the item without any looting bonus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FindChance = 1.0f;

	/** World-state flag raised when the item is found. Leave empty for none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag FoundFlag;

	/** Shown when the item is found, for example "Colourful feathers acquired." */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect")
	FText FoundMessage;

	/** Shown when the spot holds nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect")
	FText NothingFoundMessage;

	/** Seconds the spot stays after it was inspected. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Inspect", meta = (ClampMin = "0.1", Units = "s"))
	float LingerSeconds = 5.0f;

private:
	bool bInspected = false;
};
