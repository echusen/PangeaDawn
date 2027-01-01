// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Definitions/PangeaDefinitionFragment.h"
#include "GameplayTagContainer.h"

#include "Items/ACFItem.h"

#include "PangeaTamingFragment.generated.h"

class AAIController;
class APangeaTamingStruggle;
class UACFItem;
class UCurveFloat;
class UGameplayAbility;
class UGameplayEffect;

/**
 * Defines a single stat requirement for taming.
 */
USTRUCT(BlueprintType)
struct FTameStatRequirement
{
	GENERATED_BODY()

	// GAS Attribute (e.g., Attributes.Dexterity)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taming|Requirements")
	FGameplayAttribute Attribute;

	// Optional UI label or design tag
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taming|Requirements")
	FGameplayTag DisplayTag;

	// Minimum required value for taming
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Taming|Requirements")
	float MinValue = 0.f;
};

/** Taming rules of a species. A creature definition without this fragment cannot be tamed. */
UCLASS(BlueprintType, EditInlineNew, meta = (DisplayName = "Taming"))
class PANGEATAMINGSYSTEM_API UPangeaTamingFragment : public UPangeaDefinitionFragment
{
	GENERATED_BODY()

public:
#pragma region Roles
	// ------------------------------------------------------------
	// --- Roles ---
	// ------------------------------------------------------------

	/** Whether this species can take the Mount role once tamed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Roles")
	bool bCanBeMount = true;

	/** Whether this species can take the Companion role once tamed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Roles")
	bool bCanBeCompanion = true;

	/** AI controller that possesses the creature when it becomes a tamed mount. Leave empty to keep the current controller. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Roles")
	TSubclassOf<AAIController> TamedMountAIController;

	/** AI controller that possesses the creature when it becomes a tamed companion. Leave empty to keep the current controller. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Roles")
	TSubclassOf<AAIController> TamedCompanionAIController;
#pragma endregion

#pragma region Tame Requirements
	// ------------------------------------------------------------
	// --- Tame Requirements ---
	// ------------------------------------------------------------

	/** Nobody can tame it in the wild. It is tame only when it hatched in the player's stable and grew up there. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Requirements")
	bool bOnlyRaised = false;

	/** Item the tamer must carry to attempt a tame. It is consumed on success. Leave empty for no item requirement. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Requirements")
	TSubclassOf<UACFItem> RequiredTamingItem;

	/** How many of RequiredTamingItem the tamer must carry, and how many a successful tame consumes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Requirements")
	int32 RequiredItemCount = 1;

	/** Attribute minimums the tamer must meet to attempt a tame. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Requirements")
	TArray<FTameStatRequirement> StatRequirements;
#pragma endregion

#pragma region Tame Behaviour
	// ------------------------------------------------------------
	// --- Tame Behavior ---
	// ------------------------------------------------------------

	/**
	 * Zero tames with a single minigame round. Otherwise the tamer wins the creature's trust by feeding it this many times
	 * while crouched. Every feeding is one minigame round; a successful one consumes RequiredTamingItem.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior", meta = (ClampMin = "0"))
	int32 FeedingsToTame = 0;

	/** Seconds the creature needs between two feedings. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior", meta = (ClampMin = "0.0", Units = "s"))
	float FeedingInterval = 4.0f;

	/** Experience the tamer gets for a successful tame. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior", meta = (ClampMin = "0"))
	int32 TameExperience = 100;

	/** Time limit of one minigame round, in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior")
	float TameDuration = 5.f;

	/** Good presses that win one minigame round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Minigame", meta = (ClampMin = "1"))
	int32 HitsToCalm = 3;

	/** Bad presses the creature forgives in one round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Minigame", meta = (ClampMin = "0"))
	int32 MistakesAllowed = 2;

	/** Set for large creatures: one round forgives one more mistake for each point the tamer has in UPangeaAttributeSet::LargeTaming. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Minigame")
	bool bLargeCreature = false;

	/** Width of the calm zone as a share of the bar. Smaller is harder. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Minigame", meta = (ClampMin = "0.05", ClampMax = "0.8"))
	float CalmZoneSize = 0.28f;

	/** Bars the marker crosses per second. Higher is harder. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Minigame", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float MarkerSpeed = 0.8f;

	/**
	 * Set for small creatures that are caught by hand. The tamer sneaks up, grabs the creature and holds on: each pull asks for
	 * one direction key, HitsToCalm times, with MistakesAllowed. The food follows at the end, so FeedingsToTame should be 1.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Struggle")
	TSubclassOf<APangeaTamingStruggle> StruggleClass;

	/** Time to answer the first pull of a struggle. Later pulls are a little faster. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Struggle", meta = (ClampMin = "0.3", Units = "s"))
	float SecondsPerPull = 1.4f;

	/** Seconds the fail tag stays on the tamer after a failed attempt, blocking a retry. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior")
	float RetryTameCooldown = 5.f;

	/** Whether the creature runs away with RunawayActionTag after a failed round. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior")
	bool bRunAwayOnFail = true;

	/** ACF action triggered on the creature after a failed tame. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior")
	FGameplayTag RunawayActionTag = FGameplayTag::RequestGameplayTag(TEXT("Actions.Flee"));

	/** Optional difficulty curve for the taming minigame. Native code does not read it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Taming|Behavior")
	TObjectPtr<UCurveFloat> TameDifficultyCurve = nullptr;
#pragma endregion

#pragma region GAS Integration
	// ------------------------------------------------------------
	// --- GAS Integration ---
	// ------------------------------------------------------------

	/** ACF action triggered on the tamer to start a tame attempt. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS")
	FGameplayTag TameAbilityTag;

	/** Abilities granted to the creature, on the authority, when it is tamed or restored as tamed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS")
	TArray<TSubclassOf<UGameplayAbility>> AbilitiesGrantedWhenTamed;

	/** Gameplay effects applied to the creature once, when a tame succeeds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS")
	TArray<TSubclassOf<UGameplayEffect>> EffectsOnTameSuccess;
#pragma endregion

#pragma region Gameplay Tags
	// ------------------------------------------------------------
	// --- Gameplay Tags ---
	// ------------------------------------------------------------

	// State tags (used by AI / Behavior Trees)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|State")
	FGameplayTag WildStateTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.State.Wild"));

	/** Loose tag on the creature while it is hostile. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|State")
	FGameplayTag HostileStateTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.State.Hostile"));

	/** Loose tag on the creature while it is tamed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|State")
	FGameplayTag TamedStateTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.State.Tamed"));

	// Team tags (team switching on tame)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Team")
	FGameplayTag WildTeamTag = FGameplayTag::RequestGameplayTag(TEXT("Teams.Neutral"));

	/** ACF team the creature joins when it is initialized as hostile. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Team")
	FGameplayTag HostileTeamTag = FGameplayTag::RequestGameplayTag(TEXT("Teams.Enemies"));

	/** ACF team the creature joins when it is tamed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Team")
	FGameplayTag TamedTeamTag = FGameplayTag::RequestGameplayTag(TEXT("Teams.Companions"));

	// Role tags (for identification)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Role")
	FGameplayTag MountRoleTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.Role.Mount"));

	/** Loose tag on the creature while its tamed role is Companion. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Role")
	FGameplayTag CompanionRoleTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.Role.Companion"));

	// Attempt tags (used for cooldowns and state tracking)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Attempt")
	FGameplayTag InProgressTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.Attempt.InProgress"));

	/** Tag reserved for a successful attempt. Native code does not apply it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Attempt")
	FGameplayTag SuccessTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.Attempt.Success"));

	/** Loose tag on the tamer after a failed attempt. It blocks a retry until RetryTameCooldown has passed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tags|Attempt")
	FGameplayTag FailTag = FGameplayTag::RequestGameplayTag(TEXT("Tame.Attempt.Fail"));
#pragma endregion
};
