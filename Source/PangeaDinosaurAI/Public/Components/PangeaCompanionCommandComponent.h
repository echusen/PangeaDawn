#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "WorldPartition/WorldPartitionStreamingSource.h"

#include "Commands/PangeaCompanionOrder.h"
#include "Settings/PangeaCompanionSettings.h"

#include "PangeaCompanionCommandComponent.generated.h"

class AACFAIController;
class AACFCharacter;
class APDDinosaurBase;
class APlayerController;
class UAbilitySystemComponent;
class UGameplayEffect;
struct FACFDamageEvent;

/**
 * The player's side of companion control: it keeps the list of tamed creatures, runs the command wheel, carries out
 * orders through ACF's AI commands and decides how many creatures travel with the player or live at the stable. Put it on the player controller, so it keeps working while riding.
 * Its distances and rules are in the Project Settings under Pangea > Companions.
 */
UCLASS(ClassGroup = (Pangea), Blueprintable, meta = (BlueprintSpawnableComponent))
class PANGEADINOSAURAI_API UPangeaCompanionCommandComponent : public UActorComponent, public IWorldPartitionStreamingSourceProvider
{
	GENERATED_BODY()

public:
	UPangeaCompanionCommandComponent();

	/** Opens the command wheel. Hold the key, point with the mouse or right stick, release to give the order. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Companions")
	void OpenWheel();

	/** Closes the wheel and gives the order it points at, if any. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Companions")
	void CloseWheel();

	/** True while the wheel is open. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	bool IsWheelOpen() const
	{
		return bWheelOpen;
	}

	/** Order the open wheel points at. Returns false while it points at nothing. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	bool GetPointedOrder(EPangeaCompanionOrder& OutOrder) const;

	/** Gives Order to the chosen recipient, or to every free companion in Command Range. One that likes the player too little only follows. Returns how many obey. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Companions")
	int32 GiveOrder(EPangeaCompanionOrder Order);

	/** Chooses the next creature as the recipient of orders; after the last one, everyone again. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Companions")
	void SelectNextRecipient();

	/** Creature that gets the next order, or null when everyone does. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	APDDinosaurBase* GetRecipient() const
	{
		return Recipient.Get();
	}

	/** Companion component of the first player, or null. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions", meta = (WorldContext = "WorldContext"))
	static UPangeaCompanionCommandComponent* FindCommander(const UObject* WorldContext);

	/** Living tamed creatures that travel with the player, in the order they were first seen. Without those at the stable. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	TArray<APDDinosaurBase*> GetCompanions() const;

	/** Tamed creatures that lost all their health and wait to be revived at the camp. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	TArray<APDDinosaurBase*> GetPackedCompanions() const;

	/** Brings every packed companion back next to the player with full health. The rest point of the camp calls it. Returns how many came. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Companions")
	int32 RevivePackedCompanions();

	/** Uses up the Revive Item of the companion settings to bring back a fallen companion where it lies. Returns false without enough of them. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Companions")
	bool ReviveWithItem(APDDinosaurBase* Creature);

	/** True while Creature is close enough and free to give the player its CompanionEffect. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	bool IsHelping(const APDDinosaurBase* Creature) const;

	/** Every tamed creature at the stable, or every one with the player. Also those that are down, because they keep their place. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stable")
	TArray<APDDinosaurBase*> GetHerd(bool bAtStable) const;

	/** Level of the player's stable, from 1. It decides how many creatures fit at the stable and how many travel with the player. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stable")
	int32 GetStableLevel() const;

	/** Limits of the current stable level. The levels are in the Project Settings under Pangea > Companions. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stable")
	FPangeaStableLevel GetStableLevelRules() const;

	/** False when as many creatures travel with the player as the stable level allows. Then the player can tame no other one. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stable")
	bool HasFreeCompanionSlot() const;

	/** Checks whether TakeAlong would work. OutReason says why not. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stable")
	bool CanTakeAlong(const APDDinosaurBase* Creature, FText& OutReason) const;

	/** Takes Creature from the stable to the companions; it comes to the player and follows. Returns false with a reason when it cannot. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Stable")
	bool TakeAlong(APDDinosaurBase* Creature, FText& OutReason);

	/** True when there is a next stable level and the player carries what it costs. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stable")
	bool CanUpgradeStable() const;

	/** Pays for the next stable level and reaches it. Returns false, and takes nothing, when the player cannot pay. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Stable")
	bool UpgradeStable();

	/** What the next stable level brings and costs, with what the player has of it. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stable")
	FText GetStableUpgradeText() const;

	/** What Creature does right now, for example "Following". */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	FText GetActivityText(const APDDinosaurBase* Creature) const;

	/** Name of Order for the player. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	static FText GetOrderText(EPangeaCompanionOrder Order);

	/** Order at Pointer, a direction with Y up and length 0 to 1. Returns false near the middle. */
	static bool GetOrderAt(const FVector2D& Pointer, EPangeaCompanionOrder& OutOrder);

	/** Pawn the companions follow: the player or the creature the player rides. */
	APawn* GetLeader() const;

	/** Target of the attack order that is being given. */
	AActor* GetAttackTarget() const
	{
		return AttackTarget.Get();
	}

	/** Keeps the surroundings of every companion loaded, however far the player walks. */
	virtual bool GetStreamingSources(TArray<FWorldPartitionStreamingSource>& StreamingSources) const override;

	virtual const UObject* GetStreamingSourceOwner() const override
	{
		return this;
	}

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** The leader hit something or was hit: following companions join in. */
	UFUNCTION()
	void HandleLeaderInflictedDamage(const FACFDamageEvent& DamageEvent);

	UFUNCTION()
	void HandleLeaderReceivedDamage(const FACFDamageEvent& DamageEvent);

	/** A tamed creature and what its AI has been told so far. */
	struct FCompanion
	{
		TWeakObjectPtr<APDDinosaurBase> Creature;

		/** Controller that knows the Pangea commands. A dismount or a load gives the creature a new one. */
		TWeakObjectPtr<AACFAIController> BriefedController;

		/** Order revision that BriefedController carries out. */
		int32 Revision = INDEX_NONE;

		/** How often in a row a creature of the stable stood idle away from its spot. */
		int32 IdleChecks = 0;
	};

	void RefreshCompanions();
	void RememberHome(const APDDinosaurBase& Creature);
	void RefreshPacked();

	/** Offers to revive Creature while it lies within the player's reach. A fallen body does not touch ACF's interaction sphere. */
	void UpdateRevivePrompt(APDDinosaurBase& Creature) const;
	void ReturnToField(APDDinosaurBase& Creature, const FVector& Place, float HealthShare) const;
	void UpdateLeader();

	/** Gives the player the effects of the companions that help right now, and takes back the others. */
	void UpdateEffects();

	void UpdateCompanion(FCompanion& Companion) const;

	/** Sends a creature of the stable back to its spot, for example after a fight, and puts it there when it finds no way. */
	void KeepAtStable(FCompanion& Companion, const AACFAIController& AIController) const;

	/** ACF puts every follower that catches up on the same point. Bodies inside each other cannot walk, so this one moves beside. */
	void StepApart(APDDinosaurBase& Creature) const;

	/** Next stable level, or null at the highest one. */
	const FPangeaStableLevel* GetNextStableLevel() const;
	int32 CountCarried(const TSoftClassPtr<UACFItem>& Item) const;
	void JoinFight(AActor* Enemy);
	void SetWheelOpen(bool bOpen);
	bool FindPointedPlace(FVector& OutPlace) const;
	AActor* FindPointedTarget() const;
	void Notify(const FText& Message) const;

	APlayerController* GetPlayer() const;

	/**
	 * Middle of the map cell that each placed companion belongs to. A creature disappears together with its cell, even
	 * when it stands next to the player, so these cells stay loaded.
	 */
	UPROPERTY(SaveGame)
	TArray<FVector> CompanionHomes;

	UPROPERTY(SaveGame)
	int32 StableLevel = 1;

	TArray<FCompanion> Companions;
	TArray<TWeakObjectPtr<APDDinosaurBase>> Packed;

	/** Companion effects that EffectTarget has now. */
	TMap<TSubclassOf<UGameplayEffect>, FActiveGameplayEffectHandle> Effects;
	TWeakObjectPtr<UAbilitySystemComponent> EffectTarget;
	TWeakObjectPtr<APDDinosaurBase> Recipient;
	TWeakObjectPtr<AActor> AttackTarget;
	TWeakObjectPtr<AACFCharacter> ObservedLeader;
	FTimerHandle RefreshTimer;
	double LastRefreshSeconds = 0.0;
	FVector2D WheelPointer = FVector2D::ZeroVector;
	bool bWheelOpen = false;
};
