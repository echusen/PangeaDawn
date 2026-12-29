#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "PangeaCreatureFleeComponent.generated.h"

class AACFCharacter;
class AActor;
class UPangeaCreatureFleeComponent;
struct FACFDamageEvent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPangeaCreatureFleeSignature, UPangeaCreatureFleeComponent*, FleeComponent);

/**
 * Makes an ACF AI creature run away and leave the world instead of fighting to the death (Doros, board N0073 and
 * spec A5).
 *
 * The creature flees when its health drops to FleeHealthFraction, when it is hit before it noticed anyone (an attack
 * from stealth), or when a crouched player creeps within StealthApproachRadius while it has no target. Fleeing takes
 * it out of its spawn group, switches it to FleeTeam so it stops fighting, and sends it away from the threat along the
 * navmesh. After DespawnSeconds it disappears and OnFled fires, which quest objectives count as "fled".
 *
 * Add it to a creature through the character data asset's ACF Components fragment. Server only.
 */
UCLASS(Blueprintable, ClassGroup = (Pangea), meta = (BlueprintSpawnableComponent))
class PANGEAQUESTS_API UPangeaCreatureFleeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaCreatureFleeComponent();

	/** Starts fleeing from Threat (may be null, then from the nearest player). Does nothing when already fleeing or dead. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Flee")
	void Flee(AActor* Threat);

	/**
	 * When false, the creature stays in the world after its flight: OnFled fires, its AI starts again, and whoever made it
	 * flee can move it. Use it for a creature the story needs again.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Flee")
	void SetLeavesWorld(bool bNewLeavesWorld);

	/** True from the moment the creature starts fleeing until it despawns. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Flee")
	bool IsFleeing() const;

	/** True once the creature has fled and left the world. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Flee")
	bool HasFled() const;

	/** Broadcast when the creature starts fleeing. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Flee")
	FPangeaCreatureFleeSignature OnFleeStarted;

	/** Broadcast just before the creature that fled is removed from the world. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Flee")
	FPangeaCreatureFleeSignature OnFled;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Flee once health is at or below this fraction of its maximum after a hit. 0 disables it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Flee", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FleeHealthFraction = 0.35f;

	/** Flee when hit while the creature had no target, which is what an attack from stealth looks like. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Flee")
	bool bFleeWhenHitUnaware = true;

	/** Flee when a crouched player comes this close while the creature has no target. 0 disables it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Flee", meta = (ClampMin = "0.0", Units = "cm"))
	float StealthApproachRadius = 0.0f;

	/** How far from the threat the creature runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Flee", meta = (ClampMin = "100.0", Units = "cm"))
	float FleeDistance = 3000.0f;

	/** Seconds after the flee starts before the creature disappears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Flee", meta = (ClampMin = "0.1", Units = "s"))
	float DespawnSeconds = 8.0f;

	/** Combat team the creature joins while it flees, so nobody's AI treats it as a fighter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Flee", meta = (Categories = "Teams"))
	FGameplayTag FleeTeam;

	/** Seconds between checks of the creature's awareness and of a sneaking player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Flee", meta = (ClampMin = "0.05", Units = "s"))
	float CheckInterval = 0.25f;

private:
	UFUNCTION()
	void HandleDamageReceived(const FACFDamageEvent& DamageEvent);

	void CheckAwareness();
	void RunAway();
	void FinishFlight();

	AACFCharacter* GetCreature() const;
	bool IsCreatureAware() const;
	AActor* FindNearestPlayerPawn(float MaxDistance, bool bCrouchedOnly) const;

	TWeakObjectPtr<AActor> FleeThreat;
	FTimerHandle CheckTimer;
	FTimerHandle DespawnTimer;
	FTimerHandle RepathTimer;
	bool bAwareAtLastCheck = false;
	bool bFleeing = false;
	bool bFled = false;
	bool bLeavesWorld = true;
};
