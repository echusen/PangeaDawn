#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ALSSavableInterface.h"
#include "GameplayTagContainer.h"
#include "PangeaSearchArea.generated.h"

class APangeaSearchArea;
class UAMSMapMarkerComponent;
class UAQSQuestTargetComponent;
class UPrimitiveComponent;
class USphereComponent;
struct FHitResult;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPangeaSearchAreaSearchedSignature, APangeaSearchArea*, SearchArea);

/**
 * A place on the map the player has to search, such as the perimeters where the axe may lie (board N0068).
 *
 * The area counts as searched when the player walks into its sphere while a search objective for its group is active,
 * so walking through it earlier does not spend it. Once searched it removes its quest target, which takes it off the map
 * and out of later objectives. Areas of one group are searched in any order; the objective decides which one counts.
 */
UCLASS(Blueprintable)
class PANGEAQUESTS_API APangeaSearchArea : public AActor, public IALSSavableInterface
{
	GENERATED_BODY()

public:
	APangeaSearchArea();

	/** Search group this area belongs to. Search objectives watch every area of their group. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Search Area")
	FGameplayTag GetSearchGroup() const;

	/** True once the player has searched this area. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Search Area")
	bool IsSearched() const;

	/** Marks the area searched now, as if the player had walked in. Does nothing when it is already searched. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Search Area")
	void MarkSearched();

	/** True for the area that holds the item when only one area is offered (Scared Woman reassured, board n_964452). */
	UFUNCTION(BlueprintPure, Category = "Pangea|Search Area")
	bool IsPreferredArea() const;

	/** True once the area was taken out of its search. Excluded areas cannot be searched and have no marker. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Search Area")
	bool IsExcluded() const;

	/** Takes the area out of every search of its group and removes its quest target. Cannot be undone. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Search Area")
	void Exclude();

	/** Searches the area if a player pawn is standing in it. Called when a search for its group starts. */
	void SearchIfPlayerInside();

	// IALSSavableInterface
	virtual void OnLoaded_Implementation() override;

	/** Broadcast once, when the area is searched. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Search Area")
	FPangeaSearchAreaSearchedSignature OnSearched;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Walking into this sphere searches the area. Scale its radius to the size of the place. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Search Area")
	TObjectPtr<USphereComponent> SearchVolume;

	/** Quest target for map and compass markers. Give it the Target Tag that the search objectives reference. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Search Area")
	TObjectPtr<UAQSQuestTargetComponent> QuestTarget;

	/**
	 * Compass and world pin. ACF's quest marker manager (on the player controller) shows it while the tracked quest's
	 * objective targets this area. Removed once the area is searched or excluded. Set its icon and widget per instance.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Search Area")
	TObjectPtr<UAMSMapMarkerComponent> QuestMarker;

	/** Search group this area belongs to, for example Pangea.SearchArea.Axe. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Search Area", meta = (Categories = "Pangea.SearchArea"))
	FGameplayTag SearchGroup;

	/** This area holds the item when a search objective offers only one area of the group. Mark one area per group. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Search Area")
	bool bPreferredArea = false;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	bool CanBeSearchedBy(const AActor* Actor) const;
	void UnregisterQuestTarget();

	UPROPERTY(SaveGame)
	bool bSearched = false;

	UPROPERTY(SaveGame)
	bool bExcluded = false;
};
