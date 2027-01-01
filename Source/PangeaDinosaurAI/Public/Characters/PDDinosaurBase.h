// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ALSSavableInterface.h"
#include "Actors/ACFCharacter.h"
#include "Interfaces/PDDefinitionProviderInterface.h"
#include "Interfaces/PDCreatureIdentityInterface.h"
#include "Commands/PangeaCompanionOrder.h"
#include "PDDinosaurBase.generated.h"


class IPDTameableInterface;
class UALSLoadAndSaveComponent;
class UPangeaCreatureDefinition;
class UACFMountComponent;
class UACFVaultComponent;

/**
 * 
 */
UCLASS()
class PANGEADINOSAURAI_API APDDinosaurBase : public AACFCharacter,
	public IACFInteractableInterface,
	public IPDDefinitionProviderInterface,
	public IPDCreatureIdentityInterface
{
	GENERATED_BODY()

	//Constructor
	APDDinosaurBase(const FObjectInitializer& ObjectInitializer);

public:
	// Unreal Engine
	virtual void PreInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void NotifyControllerChanged() override;
	void ChangeVelocityState();
	virtual void Tick(float DeltaTime) override;
	
	// Interfaces
	virtual bool CanBeInteracted_Implementation(class APawn* Pawn) override;
	virtual void OnInteractedByPawn_Implementation(class APawn* Pawn, const FString& interactionType = "") override;
	virtual FText GetInteractableName_Implementation() override;
	virtual UPangeaCreatureDefinition* GetCreatureDefinition_Implementation() const override;
	virtual bool SetCreatureDefinition_Implementation(UPangeaCreatureDefinition* Definition) override;
	virtual FGuid GetCreatureId_Implementation() const override { return CreatureId; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
	UFUNCTION()
	virtual TArray<UActorComponent*> GetComponentsToSave_Implementation() const override;

	/**
	 * Server only. Makes this wild creature fight Offender, for example after a hit or a stolen egg. It joins ProvokedTeam
	 * until it has had no valid enemy for CalmDownSeconds, then returns to its own team. Ignored for tamed or dead creatures.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Pangea|Temper")
	void Provoke(AActor* Offender);

	/** True while the creature fights because it was provoked. */
	UFUNCTION(BlueprintPure, Category="Pangea|Temper")
	bool IsProvoked() const { return bProvoked; }

	/** True while the creature is provoked or has an enemy as its target. */
	UFUNCTION(BlueprintPure, Category="Pangea|Temper")
	bool IsFighting() const;

	/** True when a taming component on this creature reports the Tamed state. */
	UFUNCTION(BlueprintPure, Category="Pangea|Temper")
	bool IsTamed() const;

	/** Works for people, like the draft animal of a mining convoy: it ignores its wild senses and never hunts, flees or investigates. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pangea|Temper")
	bool bDomestic = false;

	/** Order a tamed creature follows. Attack is never kept: it ends with the fight. Saved with the creature. */
	UFUNCTION(BlueprintPure, Category="Pangea|Companion")
	EPangeaCompanionOrder GetCompanionOrder() const { return CompanionOrder; }

	/** Remembers the order; UPangeaCompanionCommandComponent carries it out. Destination only matters for GoThere. */
	void SetCompanionOrder(EPangeaCompanionOrder NewOrder, const FVector& Destination = FVector::ZeroVector);

	/** True for a tamed creature that lives at the stable. It takes no orders and gives no bonus until the player takes it along. Saved with the creature. */
	UFUNCTION(BlueprintPure, Category="Pangea|Companion")
	bool IsAtStable() const { return bAtStable; }

	/** Place in the yard where a creature of the stable stands, or walks to. */
	FVector GetStableSpot() const { return StableSpot; }

	/**
	 * Server only. Moves a tamed creature to the stable, where it goes to Spot, or back to the player, whom it then follows.
	 * Checks no limits: use the stable's SendToStable and the companion component's TakeAlong for that.
	 */
	void SetAtStable(bool bNewAtStable, const FVector& Spot = FVector::ZeroVector);

	/** True for a creature of the stable behind the closed fence while no enemy is in the yard. Wild creatures ignore it, and it ignores them. */
	UFUNCTION(BlueprintPure, Category="Pangea|Companion")
	bool IsSheltered() const { return bSheltered; }

	/** Server only. The stable tells its creatures several times a second, so this is not saved. */
	void SetSheltered(bool bNewSheltered);

	/** Server only. Attacks Intruder, unless the creature already fights. */
	void DefendAgainst(AActor& Intruder);

	/** Puts the creature on open ground at most Radius from Place, or on Place itself when nothing around it is free. */
	void PlaceAt(const FVector& Place, float Radius);

	/** Where GoThere leads: the spot at the workplace while the creature works, its spot at the stable, otherwise the ordered place. */
	FVector GetOrderDestination() const;

	/**
	 * Server only. Puts a tamed creature to work at NewWorkplace, for example a mine: it goes to WorkSpot, ignores orders
	 * and cannot be ridden. Null ends the work. Not saved here; the workplace saves it and assigns the creature again.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Pangea|Companion")
	void SetWorkplace(AActor* NewWorkplace, FVector WorkSpot);

	/** Actor the creature works for, or null. */
	UFUNCTION(BlueprintPure, Category="Pangea|Companion")
	AActor* GetWorkplace() const { return Workplace.Get(); }

	/** True while the creature works somewhere, even when the workplace itself is not loaded right now. */
	UFUNCTION(BlueprintPure, Category="Pangea|Companion")
	bool IsAtWork() const { return !Workplace.IsExplicitlyNull(); }

	/**
	 * True when a tamed creature has lost all its health. It does not die for good: after its collapse it leaves the field
	 * and waits until it is revived at the camp. IsAlive is false meanwhile, so every system treats it as gone.
	 */
	UFUNCTION(BlueprintPure, Category="Pangea|Companion")
	bool IsPacked() const { return !IsAlive() && IsTamed(); }

	/** Server only. Brings a packed creature back on open ground near Place, on its feet and with HealthShare of its health. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Pangea|Companion")
	void Unpack(FVector Place, float HealthShare = 1.0f);

	/** How much the creature likes the player, from 0 to 100. A creature that cannot be tamed likes nobody. */
	UFUNCTION(BlueprintPure, Category="Pangea|Companion")
	float GetAffection() const;

	/** Server only. Adds Amount, which may be negative, to the affection. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Pangea|Companion")
	void ChangeAffection(float Amount);

	/** Increases with every change of order or workplace, so a listener knows when to carry it out again. */
	int32 GetOrderRevision() const { return OrderRevision; }

protected:
	/** Team the creature fights for while provoked. It must be hostile to the player's team. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pangea|Temper", meta=(Categories="Teams"))
	FGameplayTag ProvokedTeam;

	/** Seconds without a valid enemy after which a provoked creature calms down. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pangea|Temper", meta=(ClampMin="1.0", Units="s"))
	float CalmDownSeconds = 8.0f;

	void EnsureDefaultCombatStatRow(bool bReinitializeIfAssigned);
	void ConfigureCombatCollision();

	// Actor Components
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UACFMountComponent> MountComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UACFVaultComponent> VaultComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UALSLoadAndSaveComponent> ALSLoadAndSaveComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Replicated, SaveGame, Category="Definition", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UPangeaCreatureDefinition> CreatureDefinition;

	/** Generated on authority at actor initialization, never on a CDO or snapshot query. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Replicated, SaveGame, Category="Identity")
	FGuid CreatureId;
	
	UFUNCTION(BlueprintCallable, Category="Dinosaur Movement")
	void Accelerate(float Value);
	
	UFUNCTION(BlueprintCallable, Category="Dinosaur Movement")
	void Brake(float Value);

public:
	virtual void OnLoaded_Implementation() override;

protected:
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadWrite, Category="Dinosaur Movement")
	bool bIsAccelerating;

	UPROPERTY(VisibleDefaultsOnly, BlueprintReadWrite, Category="Dinosaur Movement")
	bool bIsBraking;

	UPROPERTY(VisibleDefaultsOnly, BlueprintReadWrite, Category="Dinosaur Movement")
	FName HeadSocket;

	UPROPERTY(VisibleDefaultsOnly, BlueprintReadWrite, Category="Dinosaur Movement")
	float DefaultAcceleration = 10.0f;

	UPROPERTY(VisibleDefaultsOnly, BlueprintReadWrite, Category="Dinosaur Movement")
	float DefaultDeceleration = -0.2f;

	UPROPERTY(VisibleDefaultsOnly, BlueprintReadWrite, Category="Dinosaur Movement")
	TSoftClassPtr<AACFCharacter> PlayerRider;

private:
	IPDTameableInterface* GetTameable() const;

	/** Wild creatures fight back when a hostile entity hurts them. */
	UFUNCTION()
	void HandleWildHurt(const FACFDamageEvent& DamageEvent);

	/** Makes the players' interaction prompts follow the start and the end of a fight. */
	void RefreshPromptOnTemperChange();

	/** A tamed creature ran out of health. */
	UFUNCTION()
	void HandleDowned(AACFCharacter* Creature);

	/** Takes the downed creature off the field. The actor stays, because it carries the saved state. */
	void Pack();

	void UpdateProvoked();
	void CalmDown();

	/** Team to return to once calm. Only valid while bProvoked is set. */
	FGameplayTag CalmTeam;

	FTimerHandle ProvokedTimer;
	FTimerHandle PackTimer;
	float SecondsWithoutEnemy = 0.0f;
	bool bProvoked = false;
	bool bWasFighting = false;

	UPROPERTY(SaveGame)
	EPangeaCompanionOrder CompanionOrder = EPangeaCompanionOrder::Follow;

	UPROPERTY(SaveGame)
	FVector OrderedPlace = FVector::ZeroVector;

	UPROPERTY(SaveGame)
	bool bAtStable = false;

	UPROPERTY(SaveGame)
	FVector StableSpot = FVector::ZeroVector;

	bool bSheltered = false;

	TWeakObjectPtr<AActor> Workplace;
	FVector WorkplaceSpot = FVector::ZeroVector;
	int32 OrderRevision = 0;
};
