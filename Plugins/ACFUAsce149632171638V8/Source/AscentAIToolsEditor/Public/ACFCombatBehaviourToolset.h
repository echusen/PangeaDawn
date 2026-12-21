// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "ACFAIToolsTypes.h"
#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "ACFCombatBehaviourToolset.generated.h"

/** One combat state of the behaviour: when the AI enters it, how it moves and how far it wants to be. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFCombatStateSpec
{
	GENERATED_BODY()

	/** MeleeCombat, ChaseTarget, RangedCombat, StudyTarget or Flee. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString CombatState;

	/** Chance in [0, 100] that the state is picked once its conditions pass. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float TriggerChancePercentage = 100.f;

	/** The locomotion the agent switches to in this state: Idle, Walk, Jog or Sprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LocomotionState = TEXT("Walk");

	/** Forces a rotation mode while the state lasts, e.g. to keep a ranged agent aiming while it flees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bOverrideRotationMode = false;

	/** Strafing or ForwardFacing; only read when bOverrideRotationMode is set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString RotationMode = TEXT("ForwardFacing");

	/**
	 * Conditions that must all pass for the state to be entered (see ListConditionClasses). An
	 * ACFDistanceActionCondition also gives the state its ideal distance, which the behaviour tree uses to
	 * approach or keep away from the target.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFToolObjectSpec> Conditions;
};

/** One action the AI can perform while it is in a combat state. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFCombatActionSpec
{
	GENERATED_BODY()

	/** The combat state this action belongs to, as in FACFCombatStateSpec.CombatState. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString CombatState;

	/** The action tag to trigger, e.g. "ACFAction.Attack.Melee". It must exist in the character's ability set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ActionTag;

	/** Relative chance of being picked among the actions of the same state. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float Weight = 1.f;

	/** How long the behaviour tree waits after the action before it picks the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float BTWaitTime = 0.5f;

	/** Front, Back, Left or Right: the direction the target must be in for the action to be allowed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString AllowedFromDirection = TEXT("Front");

	/** ELow, EMedium or EHigh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Priority = TEXT("ELow");

	/** Makes the agent take a group attack ticket before the action, so that allies attack in turns. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bRequiresTicket = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float TicketDuration = 1.f;
};

/** An ACF combat behaviour Data Asset: the combat states of an AI and the actions it performs in each of them. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFCombatBehaviourSpec
{
	GENERATED_BODY()

	/** DataAsset path, e.g. "/Game/MyProject/AI/DA_CombatBehaviour_Archer". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString AssetPath;

	/** Optional UACFCombatBehaviorDataAsset subclass for new assets; empty uses the base class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString DataAssetClass;

	/** Must be true to update a Data Asset that already exists. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bOverwriteExisting = false;

	/**
	 * Property path -> value from DescribeCombatBehaviour, e.g. "bNeedsWeapon" -> "false",
	 * "DefaultCombatState" -> "ERangedCombat". Only the listed properties change.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TMap<FString, FString> Properties;

	/**
	 * When not empty, replaces the combat states. They are evaluated in order and the first one whose
	 * conditions pass wins, so put the most specific state first.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFCombatStateSpec> CombatStates;

	/** Set to remove every combat state when CombatStates is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bClearCombatStates = false;

	/** When not empty, replaces the actions of every combat state it mentions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFCombatActionSpec> Actions;

	/** Set to remove every action when Actions is empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bClearActions = false;
};

/**
 * Create and edit ACF combat behaviours: the Data Asset that decides which combat state an AI enters, how it
 * moves in it, how far it wants to stay from its target, and which actions it performs there. The asset is
 * handed to a character through the combat behaviour fragment of its Character Data Asset.
 * Before creating one, look for an existing behaviour to reuse.
 * Typical flow: DescribeCombatBehaviour -> ListConditionClasses -> ValidateCombatBehaviour -> SaveCombatBehaviour.
 */
UCLASS(BlueprintType, Hidden)
class ASCENTAITOOLSEDITOR_API UACFCombatBehaviourToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/** Writable combat behaviour properties, with their paths, types, enum values and defaults. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static TArray<FACFToolPropertyInfo> DescribeCombatBehaviour();

	/** Condition classes usable in FACFCombatStateSpec.Conditions. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static TArray<FACFToolClassInfo> ListConditionClasses();

	/**
	 * Writable properties of a condition class, e.g. the distance of an ACFDistanceActionCondition.
	 * @param Class Class name or path from ListConditionClasses.
	 */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static TArray<FACFToolPropertyInfo> DescribeConditionClass(const FString& Class);

	/**
	 * Reads a combat behaviour back as a spec that SaveCombatBehaviour accepts.
	 * @param BehaviourPath DataAsset path.
	 */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFCombatBehaviourSpec ExportCombatBehaviour(const FString& BehaviourPath);

	/**
	 * Checks a spec without writing anything and reports every error at once.
	 *
	 * The checks follow what the combat behaviour component actually reads. States are evaluated in order
	 * and the first one whose conditions pass wins, so a state that always passes hides the ones after it.
	 * The ideal distance of a state comes from its ACFDistanceActionCondition, so a state without one has no
	 * distance and the agent cannot approach or keep away correctly. Actions are looked up by combat state,
	 * so actions for a state that is not configured can never run.
	 */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFToolReport ValidateCombatBehaviour(const FACFCombatBehaviourSpec& Spec);

	/** Creates or updates the combat behaviour and saves it. Fails without changes if the spec is invalid. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFToolReport SaveCombatBehaviour(const FACFCombatBehaviourSpec& Spec);
};
