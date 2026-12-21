// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "ACFComboGraphToolset.generated.h"

/**
 * An instanced condition authored on a transition. Properties are written through reflection by name,
 * using the value formats DescribeComboClass reports.
 */
USTRUCT(BlueprintType)
struct ASCENTCOMBOGRAPHEDITOR_API FACFComboConditionSpec
{
    GENERATED_BODY()

    /** Class name or path from ListConditionClasses, e.g. "ACFDistanceActionCondition". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString Class;

    /** Property name to value. GameplayTags take the bare tag name; arrays take comma separated items. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TMap<FString, FString> Properties;
};

/** One node of a combo graph. */
USTRUCT(BlueprintType)
struct ASCENTCOMBOGRAPHEDITOR_API FACFComboNodeSpec
{
    GENERATED_BODY()

    /** Unique id inside the spec, referenced by transitions. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString Id;

    /**
     * start, attack or reroute. A start node is the entry the combo component matches by action tag,
     * an attack node is one montage of the chain, a reroute node only forwards the flow.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString Kind;

    /** GUID of the existing node this entry updates, as returned by ExportComboGraph. Empty for new nodes. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString NodeGuid;

    /** Optional UACFBaseComboNode subclass (see ListComboNodeClasses); empty uses the class that matches Kind. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString NodeClass;

    /** start and attack nodes: the montage this step plays, e.g. "/Game/Anims/AM_Sword_Attack_01". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString Montage;

    /**
     * start nodes: the action tag StartCombo matches, normally the tag of the attack ability that
     * triggers the chain. A start node without it can never be entered.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString TriggeringAction;

    /**
     * reroute proxy nodes: the Id of the reroute node this one forwards to. Only valid together with
     * "bIsProxyNode" -> "true" in Properties.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString TargetRerouteNode;

    /**
     * Any other node property (see DescribeComboClass), e.g. "DamageToActivate" -> "EDamageActivationType::ERightHand",
     * "TraceChannels" -> "RightHand", "ComboModifier.Modifier" for the attribute modifier of this step.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TMap<FString, FString> Properties;

    /** Editor graph position. When every node is at the origin the graph is laid out automatically. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FVector2D Position = FVector2D::ZeroVector;
};

/** A transition between two combo nodes: the input that takes it and the conditions that gate it. */
USTRUCT(BlueprintType)
struct ASCENTCOMBOGRAPHEDITOR_API FACFComboTransitionSpec
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString From;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString To;

    /**
     * The input tag that takes this transition, matched exactly against the input the combo component
     * buffered. A transition without it can never be taken.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString InputTag;

    /** Higher priority transitions are evaluated first, unless weighted priorities are used. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    int32 Priority = 0;

    /** Picks between transitions at random, proportionally to Weight, instead of by Priority. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    bool bUseWeightedPriorities = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    float Weight = 1.f;

    /** Conditions that must all be met for the transition to be taken. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TArray<FACFComboConditionSpec> Conditions;
};

/** A complete combo graph asset. */
USTRUCT(BlueprintType)
struct ASCENTCOMBOGRAPHEDITOR_API FACFComboGraphSpec
{
    GENERATED_BODY()

    /** Combo graph asset path, e.g. "/Game/MyProject/Combos/ACF_Sword_Combo". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString AssetPath;

    /** Required to modify a combo graph that already exists. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    bool bOverwriteExisting = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TArray<FACFComboNodeSpec> Nodes;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TArray<FACFComboTransitionSpec> Transitions;
};

/** What saving a combo graph spec would do, or did. */
USTRUCT(BlueprintType)
struct ASCENTCOMBOGRAPHEDITOR_API FACFComboGraphReport
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    bool bValid = false;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString AssetPath;

    /** True when the asset does not exist yet. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    bool bCreatesAsset = false;

    /** Existing nodes kept by GUID. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    int32 KeptNodes = 0;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    int32 AddedNodes = 0;

    /** Existing nodes the spec drops. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> RemovedNodes;

    /** Nodes that no start node can reach through the transitions of the spec. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> UnreachableNodes;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> Errors;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> Warnings;
};

/** A class usable as a node or a transition condition. */
USTRUCT(BlueprintType)
struct ASCENTCOMBOGRAPHEDITOR_API FACFComboClassInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString Name;

    /** Native "/Script/Module.Class" or Blueprint "/Game/Path/BP_Name.BP_Name_C". */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString ClassPath;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString Description;
};

/** One writable property of a node or condition class. */
USTRUCT(BlueprintType)
struct ASCENTCOMBOGRAPHEDITOR_API FACFComboPropertyInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString Name;

    /** C++ type, plus the allowed values for enums. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString Type;

    /** Class default, in the same text format the spec accepts. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString DefaultValue;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString Description;
};

/**
 * Create and edit ACF combo graphs: the montage chain an attack ability plays, the input that moves from
 * one step to the next, and the conditions that gate each transition. Saving writes both the runtime graph
 * and the editor graph, so the asset opens in the combo graph editor exactly as it was authored, and it
 * replaces the existing asset in place, so the abilities that reference it keep working.
 * Typical flow: ListComboNodeClasses -> DescribeComboClass -> ValidateComboGraph -> SaveComboGraph.
 */
UCLASS(BlueprintType, Hidden)
class ASCENTCOMBOGRAPHEDITOR_API UACFComboGraphToolset : public UToolsetDefinition
{
    GENERATED_BODY()

public:
    /** Node classes usable in FACFComboNodeSpec.NodeClass, native and Blueprint. */
    UFUNCTION(meta = (AICallable), Category = "ACF")
    static TArray<FACFComboClassInfo> ListComboNodeClasses();

    /** Condition classes usable in FACFComboTransitionSpec.Conditions. */
    UFUNCTION(meta = (AICallable), Category = "ACF")
    static TArray<FACFComboClassInfo> ListConditionClasses();

    /**
     * Writable properties of a node or condition class, with their names, types, enum values and defaults.
     * @param Class Class name or path from ListComboNodeClasses or ListConditionClasses.
     */
    UFUNCTION(meta = (AICallable), Category = "ACF")
    static TArray<FACFComboPropertyInfo> DescribeComboClass(const FString& Class);

    /**
     * Reads an existing combo graph as a spec, including node GUIDs and editor positions. Edit it and pass
     * it back to SaveComboGraph with bOverwriteExisting.
     * @param GraphPath Combo graph asset path.
     */
    UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
    static FACFComboGraphSpec ExportComboGraph(const FString& GraphPath);

    /**
     * Checks a spec exactly as SaveComboGraph would and writes nothing: node ids and kinds, classes,
     * properties, transitions, and which existing nodes would be kept, added or removed.
     *
     * The checks follow what the runtime actually does. A combo is entered by matching a start node that
     * has no incoming transition, so a start node without a triggering action, or one that another node
     * transitions into, is reported: the combo could never start from it. A transition is taken by comparing
     * its input tag with the buffered input, so a transition without an input tag is reported as unreachable.
     * Two transitions between the same pair of nodes collapse into one at runtime and are refused.
     * @param Spec The combo graph spec.
     * @return The report; bValid is false when SaveComboGraph would refuse it.
     */
    UFUNCTION(meta = (AICallable), Category = "ACF")
    static FACFComboGraphReport ValidateComboGraph(const FACFComboGraphSpec& Spec);

    /**
     * Creates or updates the combo graph asset from a spec, writing both the runtime and the editor graph,
     * and saves it. Raises a script error, and writes nothing, when the spec is not valid.
     * @param Spec The combo graph spec. Set bOverwriteExisting to modify an existing graph.
     * @return The report of what was written.
     */
    UFUNCTION(meta = (AICallable), Category = "ACF")
    static FACFComboGraphReport SaveComboGraph(const FACFComboGraphSpec& Spec);
};
