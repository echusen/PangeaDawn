#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "PangeaCreatureLogComponent.generated.h"

class APlayerController;
class UAUTTextBlock;
class UPangeaCreatureDefinition;
class UPangeaFootprintFocusWidget;

/** Broadcast when the player identifies a species. Name is the character name in its creature definition. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPangeaCreatureIdentifiedSignature, const FText&, Name);

/**
 * Lets the player identify species with the hunting sense (crouch and hold aim): keeping an unidentified creature near
 * the middle of the screen, within MaxDistance and in plain view, fills a ring. A full ring adds the species to the
 * creature log and gives experience. Looking away or leaving the hunting sense drains the ring instead of emptying it,
 * so a creature may pass behind a tree. Watching a creature of a species the log already has shows that creature's stats. Needs a UPangeaHunterSenseComponent on the same actor.
 */
UCLASS(Blueprintable, ClassGroup = (Hunting), meta = (BlueprintSpawnableComponent))
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaCreatureLogComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaCreatureLogComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Fill amount of the identification ring from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Creature Log")
	float GetIdentifyProgress() const
	{
		return IdentifyProgress;
	}

	/** Server only. Adds Creature's species to the log. Returns false when the log does not cover it or already has it. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Hunting|Creature Log")
	bool IdentifyCreature(const AActor* Creature);

	/** Name, level, current and maximum health, strength and endurance of Creature, one per line. Empty while its species is not identified. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Creature Log")
	FText GetCreatureStatsText(const AActor* Creature) const;

	/** True when the player has identified the species of Definition. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Creature Log")
	bool IsIdentified(const UPangeaCreatureDefinition* Definition) const;

	/** Species of the log, in the order it shows them. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Creature Log")
	const TArray<UPangeaCreatureDefinition*>& GetSpecies() const
	{
		return ObjectPtrDecay(Species);
	}

	/** Fired on the server when a species was identified. */
	UPROPERTY(BlueprintAssignable, Category = "Hunting|Creature Log")
	FPangeaCreatureIdentifiedSignature OnCreatureIdentified;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Species the player can identify, in the order the log shows them. Each needs a creature log fragment. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log")
	TArray<TObjectPtr<UPangeaCreatureDefinition>> Species;

	/** Farthest distance a creature can be identified from. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (ClampMin = "100.0", Units = "cm"))
	float MaxDistance = 2000.0f;

	/** Seconds a creature must be watched with the hunting sense. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (ClampMin = "0.1", Units = "s"))
	float WatchSeconds = 10.0f;

	/** How far from the middle of the screen a creature may be, as a fraction of the screen height. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float ScreenRadius = 0.2f;

	/** Size of the ring on the HUD. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log")
	FVector2D RingSize = FVector2D(96.0, 96.0);

private:
	UFUNCTION(Server, Reliable)
	void Server_IdentifyCreature(AActor* Creature);

	/** Returns the log entry of Creature's species, or null when the log does not cover it. */
	const UPangeaCreatureDefinition* FindEntry(const AActor* Creature) const;

	AActor* FindWatchedCreature(const APlayerController& PlayerController, bool bIdentified) const;
	void UpdateStats(APlayerController& PlayerController, const FText& Stats);
	void UpdateRing(APlayerController& PlayerController, bool bVisible);

	UPROPERTY(Transient)
	TObjectPtr<UPangeaFootprintFocusWidget> Ring;

	UPROPERTY(Transient)
	TObjectPtr<UAUTTextBlock> StatsText;

	TWeakObjectPtr<AActor> WatchedCreature;
	float IdentifyProgress = 0.0f;
};
