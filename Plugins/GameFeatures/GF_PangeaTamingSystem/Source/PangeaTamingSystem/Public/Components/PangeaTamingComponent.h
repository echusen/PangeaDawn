// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Interfaces/PDTameableInterface.h"
#include "Types/TamingTypes.h"
#include "PangeaTamingComponent.generated.h"

class AAIController;
class APangeaTamingStruggle;
class UACFCharacterDataAsset;
class UGameplayAbility;
class UGameplayEffect;
class UPangeaTamingFragment;
class UTamingWidget;
class UUserWidget;

/** Broadcast when the creature's tame state changes or is re-applied at startup or after loading. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTameStateChanged, ETameState, NewState);

/** Broadcast when the creature's tamed role is set. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTameRoleSelected, ETamedRole, Role);

/**
 * Makes its owner tameable. Owns the wild / hostile / tamed state and the tamed role of a creature,
 * checks the tamer's item and stat prerequisites, runs the taming minigame and applies the
 * resulting gameplay tags, team, AI controller, abilities and effects from the UPangeaTamingFragment
 * of its creature definition.
 */
UCLASS(Blueprintable, ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class PANGEATAMINGSYSTEM_API UPangeaTamingComponent : public UActorComponent, public IPDTameableInterface
{
	GENERATED_BODY()

public:
	UPangeaTamingComponent();

	// --- Species data ---

	/** Taming fragment of the owner's creature definition. Null when the creature cannot be tamed. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Config")
	TObjectPtr<const UPangeaTamingFragment> TamingRules = nullptr;

	// --- Runtime state ---

	/** Current tame state of the owner. Saved with the game. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "State", SaveGame)
	ETameState TamedState = ETameState::Wild;

	/** Role the owner fulfils once tamed. Saved with the game. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "State", SaveGame)
	ETamedRole TamedRole = ETamedRole::None;

	// --- Core API ---

	/** Puts the owner in the Wild state: applies the wild state tag and team, then broadcasts OnTameStateChanged. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	void InitializeWild();

	/** Puts the owner in the Hostile state: applies the hostile state tag and team, then broadcasts OnTameStateChanged. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	void InitializeHostile();

	/**
	 * Checks the prerequisites for Instigator and tells it what is missing. When they pass, starts a feeding round or
	 * triggers the configured tame action, depending on the taming rules.
	 */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	virtual void StartTameAttempt(AActor* Instigator) override;

	/**
	 * Finishes a round. Success also requires the cached instigator to still hold the required item. It tames the creature,
	 * or counts as one feeding while the species needs more of them. A failure keeps the feedings done so far.
	 */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	void OnTameResolved(bool bSuccess, ETamedRole DesiredRole);

	/** Reacts to a tame state change: shares the tamer's experience and refreshes the tamer's interactions. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	void HandleTameStateChanged(ETameState NewState);

	/** Re-applies tags, team, role and abilities after a save is loaded, without consuming items or success effects again. */
	UFUNCTION(BlueprintCallable, Category = "Load")
	virtual void HandleLoadedActor() override;

	/** Sets the tamed role, falling back to a role the species allows, and switches to that role's AI controller. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	void SetTamedRole(ETamedRole NewRole);

	/** Returns the role the owner fulfils once tamed. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	virtual ETamedRole GetTamedRole() const override
	{
		return TamedRole;
	}

	/** Returns the current tame state of the owner. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	virtual ETameState GetTameState() const override
	{
		return TamedState;
	}

	/** Tames the creature for Tamer without an attempt, food or reward. For a creature that grew up with its owner. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	virtual void BecomeTame(AActor* Tamer) override;

	/** True when the creature has taming rules and it allows at least one tamed role. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	virtual bool CanBeTamed() const override;

	virtual bool IsTooWild() const override;

	virtual FPangeaTameAttemptEnded& OnTameAttemptEnded() override
	{
		return TameAttemptEnded;
	}

	/** How much the tamed creature likes its owner, from 0 to 100. */
	UFUNCTION(BlueprintPure, Category = "Taming|Affection")
	virtual float GetAffection() const override;

	/** Server only. Adds Amount, which may be negative, to the affection. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Taming|Affection")
	virtual void ChangeAffection(float Amount) override;

	/** Server only. Petter strokes the tamed creature. Counts again only after a pause. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Taming|Affection")
	virtual void Pet(APawn* Petter) override;

	virtual bool KnowsFood() const override
	{
		return FeedingsDone > 0;
	}

	// --- Minigame ---

	/** Taming minigame widget class. Not read by native code: the minigame page is spawned from the UI.Widget.Pangea.Taming tag. */
	UPROPERTY(EditDefaultsOnly, Category = "Taming|UI")
	TSubclassOf<UTamingWidget> MinigameWidgetClass;

	/** Minigame widget currently on screen, or null when no minigame is running. */
	UPROPERTY()
	TObjectPtr<UUserWidget> ActiveMinigameWidget;

	/** Opens the taming minigame for the local player controlling Instigator. Target must be this component's owner. */
	UFUNCTION(BlueprintCallable, Category = "Taming|Minigame")
	void StartMinigame(AActor* Instigator, AActor* Target, float Duration);

	/** Closes the minigame widget and resolves the round with its result. */
	UFUNCTION(BlueprintCallable, Category = "Taming|Minigame")
	void OnMinigameResult(bool bSuccess);

	// --- Events ---

	/** Broadcast when the tame state changes or is re-applied at startup or after loading. */
	UPROPERTY(BlueprintAssignable)
	FTameStateChanged OnTameStateChanged;

	/** Broadcast when the tamed role is set. */
	UPROPERTY(BlueprintAssignable)
	FTameRoleSelected OnTameRoleSelected;

	/** Actor that started the current or most recent tame attempt. */
	UPROPERTY()
	TWeakObjectPtr<AActor> CachedInstigator;

	/** A tamed creature gets the same experience as its tamer while it is alive and at most this far away. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Config", meta = (ClampMin = "0.0", Units = "cm"))
	float SharedExperienceRadius = 5000.0f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Follows the tamer to a new pawn, for example after a respawn. */
	UFUNCTION()
	void HandleTamerPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleTamerExperienceGained(int32 CurrentExperience, int32 Gained);

	UFUNCTION()
	void HandleLevelUp(int32 NewLevel);

	/** Starts the scene in which the tamer holds a small creature. Tells the tamer when there is no room for it. */
	void StartStruggle(AActor* Instigator);

	/** Opens the minigame once the tamer has a hold. */
	void HandleStruggleHeld();

	void HandleStruggleFinished(bool bSuccess);

	/** Mistakes one round forgives, including the tamer's bonus with large creatures. */
	int32 GetMistakesAllowed() const;

	/** Opens the taming page for the player controlling the cached instigator. Returns null when that is not possible. */
	UTamingWidget* OpenMinigamePage();

	/** ACF gave the owner its definition, or another one than before. */
	UFUNCTION()
	void HandleCharacterInitialized(UACFCharacterDataAsset* CharacterData);

	void ResolveTamingRules();
	void InitializeStartupTameState();

	// --- Checks ---
	bool HasRequiredStats(AActor* Instigator, FText& OutReason) const;
	bool HasRequiredItem(AActor* Instigator) const;

	/** OutReason tells the player what to change. It stays empty when no message helps, for example for a tamed creature. */
	bool CheckTamePrerequisites(AActor* Instigator, FText& OutReason) const;

	/** Consumes one portion and tells the tamer how many are still needed. */
	void AcceptFeeding();

	/** Stops the creature's behavior while the minigame runs, so it does not wander off. */
	void SetHoldingStill(bool bHoldStill) const;

	// --- Transitions ---
	void EnterTamedState(ETamedRole DesiredRole);
	void TransitionToTamedState(ETamedRole DesiredRole);
	void TransitionToFailedState(AActor* Instigator);
	void StartTameCooldown(AActor* Instigator);

	// --- Effects & Items ---
	void ApplyTameSuccessEffects() const;
	void ConsumeTameItems() const;

	/** Feedings the creature accepted so far. Saved with the game. */
	UPROPERTY(SaveGame)
	int32 FeedingsDone = 0;

	/** Affection from 0 to 100. Negative until it changes for the first time, also in older saves. */
	UPROPERTY(SaveGame)
	float Affection = -1.0f;

	double NextFeedingTime = 0.0;
	double NextPettingTime = 0.0;

	FPangeaTameAttemptEnded TameAttemptEnded;

	/** Scene of the struggle in progress. */
	UPROPERTY(Transient)
	TObjectPtr<APangeaTamingStruggle> ActiveStruggle;

	// --- Tags & State ---
	void ClearStateTags();
	void ClearRoleTags();
	void ClearTameTags();
	void ApplyStateTags();
	void ApplyRoleTag(ETamedRole Role);

	// --- Utility ---
	void ChangeTeam(const FGameplayTag& TeamTag);
	void GrantTamedAbilities() const;
	void SwitchAIController(TSubclassOf<AAIController> NewControllerClass);
	ETamedRole DetermineFinalRole(ETamedRole DesiredRole) const;

	// --- Tag helpers ---
	inline void AddTagToActor(AActor* Actor, const FGameplayTag& Tag)
	{
		if (Actor == nullptr || !Tag.IsValid())
		{
			return;
		}

		FGameplayTagContainer Tags;
		Tags.AddTag(Tag);
		UAbilitySystemBlueprintLibrary::AddLooseGameplayTags(Actor, Tags);
	}

	inline void RemoveTagFromActor(AActor* Actor, const FGameplayTag& Tag)
	{
		if (Actor == nullptr || !Tag.IsValid())
		{
			return;
		}

		FGameplayTagContainer Tags;
		Tags.AddTag(Tag);
		UAbilitySystemBlueprintLibrary::RemoveLooseGameplayTags(Actor, Tags);
	}
};
