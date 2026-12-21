#pragma once

#include "CoreMinimal.h"
#include "AQSQuestObjective.h"
#include "GameplayTagContainer.h"
#include "PangeaRepelGroupObjective.generated.h"

class AACFCharacter;
class UACFGroupAIComponent;
class UPangeaCreatureFleeComponent;

/**
 * Quest objective: spawn the creature groups of the target spawners and complete once every creature has fled or been
 * slain ("Protect the party", board N0073 and n_869660).
 *
 * ACF's kill-group objective waits for every agent to die, so a creature that flees (UPangeaCreatureFleeComponent)
 * would keep it open forever. This one tracks each spawned creature and counts it as slain or fled in the world state
 * (DorosSlain, DorosFled), which later quests read. Point the objective's targets at ACF AI group spawners.
 */
UCLASS(meta = (DisplayName = "Pangea Repel Group Objective"))
class PANGEAQUESTS_API UPangeaRepelGroupObjective : public UAQSQuestObjective
{
	GENERATED_BODY()

protected:
	virtual void OnObjectiveStarted_Implementation() override;
	virtual void OnObjectiveCompleted_Implementation() override;
	virtual void OnObjectiveInterrupted_Implementation() override;

	/** When this world-state flag is set, the objective completes at once without spawning anything. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Repel", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag SkipWhenSet;

	/** World-state counter raised for each creature slain. Leave empty to not count. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Repel", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag SlainCounter;

	/** World-state counter raised for each creature that fled. Leave empty to not count. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Repel", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag FledCounter;

	/** Seconds between checks for new or vanished creatures. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Repel", meta = (ClampMin = "0.1", Units = "s"))
	float CheckInterval = 0.5f;

private:
	UFUNCTION()
	void HandleCreatureDeath(AACFCharacter* Creature);

	UFUNCTION()
	void HandleCreatureFled(UPangeaCreatureFleeComponent* FleeComponent);

	void CheckCreatures();
	void TrackCreature(AACFCharacter& Creature);
	void ResolveCreature(const AACFCharacter* Creature, const FGameplayTag& Counter);
	void StopTracking();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UACFGroupAIComponent>> Groups;

	TArray<TWeakObjectPtr<AACFCharacter>> Creatures;
	FTimerHandle CheckTimer;
	double StartTime = 0.0;
	bool bAnyTracked = false;
	bool bRunning = false;
};
