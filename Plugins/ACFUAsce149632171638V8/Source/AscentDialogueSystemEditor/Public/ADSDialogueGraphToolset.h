// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "ADSDialogueGraphToolset.generated.h"

/** How SetConnections treats the links that already exist in the dialogue's editor graph. */
UENUM(BlueprintType)
enum class EADSDialogueConnectionMode : uint8
{
    /** Every source node named in Connections loses its outgoing links first; every other node keeps its own. */
    ReplaceFromNode,
    /** Every link in the graph is broken first, so Connections become the whole wiring. */
    ReplaceAll,
    /** Connections are added to the links already there. */
    Add
};

/** How SetNodeEvents treats the actions or conditions a node already holds. */
UENUM(BlueprintType)
enum class EADSDialogueEventMode : uint8
{
    /** The listed entries replace an existing instance of the same class, or are appended. Unrelated entries are kept. */
    Merge,
    /** The array becomes exactly the listed entries; an empty list clears it. */
    Replace
};

/** One instanced UAGSAction or UAGSCondition: its class plus the properties to write on it. */
USTRUCT(BlueprintType)
struct ASCENTDIALOGUESYSTEMEDITOR_API FADSDialogueObjectSpec
{
    GENERATED_BODY()

    /** Class name, Blueprint asset name or class path, e.g. "ATS_StartQuest_BP" or "/Game/.../ATS_StartQuest_BP.ATS_StartQuest_BP_C". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString Class;

    /** Property name to value, in the format AQSQuestToolset.DescribeClass reports. GameplayTags take a bare tag name. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TMap<FString, FString> Properties;
};

/** One dialogue node: its runtime identity, its editor graph reference and its payload. */
USTRUCT(BlueprintType)
struct ASCENTDIALOGUESYSTEMEDITOR_API FADSDialogueNodeInfo
{
    GENERATED_BODY()

    /** Runtime GUID. This is the id every other tool in this toolset takes, and it survives every edit. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString NodeId;

    /** Object name of the runtime node, e.g. "ADSDialogueResponseNode_14". */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString NodeName;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString NodeClass;

    /** "start", "response" or "dialogue". */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString Kind;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString ParticipantTag;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString Text;

    /** NodeGuid of the UEdGraphNode wrapping this node, empty when the editor graph has no node for it. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString EditorNodeGuid;

    /** Object path of that UEdGraphNode. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString EditorNodePath;

    /** PinId of the editor input pin (Pins[0]). */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString InputPinId;

    /** PinId of the editor output pin (Pins[1]), the pin a connection leaves from. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString OutputPinId;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FVector2D EditorPosition = FVector2D::ZeroVector;

    /** Children as the runtime graph currently holds them. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> ChildNodeIds;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> ParentNodeIds;

    /** Children as the editor graph pins currently hold them. SetConnections writes this side. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> EditorChildNodeIds;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FADSDialogueObjectSpec> ActivationActions;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FADSDialogueObjectSpec> ActivationConditions;
};

/** A dialogue's graph as both the runtime and the editor graph see it. */
USTRUCT(BlueprintType)
struct ASCENTDIALOGUESYSTEMEDITOR_API FADSDialogueGraphInfo
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString AssetPath;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString DialogueClass;

    /** The dialogue's GraphId. Edits never change it. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString GraphId;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString DialogueTag;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> ParticipantTags;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString PlayerResponseMode;

    /** False when the asset has no editor graph, in which case the editing tools refuse to run. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    bool bHasEditorGraph = false;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> RootNodeIds;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FADSDialogueNodeInfo> Nodes;

    /** Editor graph links as "FromNodeId -> ToNodeId". */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> EditorConnections;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> Warnings;
};

/** One directed link, from a node's output pin to another node's input pin. */
USTRUCT(BlueprintType)
struct ASCENTDIALOGUESYSTEMEDITOR_API FADSDialogueConnection
{
    GENERATED_BODY()

    /** Runtime GUID or object name of the source node, as InspectGraph reports it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString FromNodeId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString ToNodeId;
};

/** The actions and conditions to write on one node. */
USTRUCT(BlueprintType)
struct ASCENTDIALOGUESYSTEMEDITOR_API FADSDialogueNodeEvents
{
    GENERATED_BODY()

    /** Runtime GUID or object name of the node to configure. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    FString NodeId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TArray<FADSDialogueObjectSpec> ActivationActions;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    EADSDialogueEventMode ActionMode = EADSDialogueEventMode::Merge;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TArray<FADSDialogueObjectSpec> ActivationConditions;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    EADSDialogueEventMode ConditionMode = EADSDialogueEventMode::Merge;
};

/** What an editing tool validated, what it changed and what it saved. */
USTRUCT(BlueprintType)
struct ASCENTDIALOGUESYSTEMEDITOR_API FADSDialogueEditReport
{
    GENERATED_BODY()

    /** True when the whole edit validated. False leaves the asset exactly as it was. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    bool bValid = false;

    /** False for a dry run, or when nothing had to change. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    bool bApplied = false;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    bool bSaved = false;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString AssetPath;

    /** The dialogue's GraphId, unchanged by the edit. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    FString GraphId;

    /** Links added, as "FromNodeId -> ToNodeId". */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> AddedConnections;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> RemovedConnections;

    /** Nodes whose payload or links the edit touched. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> TouchedNodes;

    /** The node's actions after the edit, for SetNodeEvents. */
    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FADSDialogueObjectSpec> ActivationActions;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FADSDialogueObjectSpec> ActivationConditions;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> Errors;

    UPROPERTY(BlueprintReadOnly, Category = "ACF")
    TArray<FString> Warnings;
};

/**
 * Graph-level tools for an existing ADS dialogue, for the branching the screenplay importer cannot express:
 * one player response leading to its own exclusive NPC node. InspectGraph reports both the runtime GUIDs and
 * the editor graph node and pin references, SetConnections writes exact directed links through the AGS graph
 * schema and rebuilds the runtime graph from them, and SetNodeEvents configures a node's instanced
 * ActivationActions and ActivationConditions. Node ids, text, participants and the dialogue's GraphId are
 * never regenerated, unrelated actions are kept, and every edit is validated whole before anything is written:
 * a refused edit leaves the asset untouched. Discover action and condition classes with
 * AQSQuestToolset.ListClasses and their properties with AQSQuestToolset.DescribeClass.
 */
UCLASS(BlueprintType, Hidden)
class ASCENTDIALOGUESYSTEMEDITOR_API UADSDialogueGraphToolset : public UToolsetDefinition
{
    GENERATED_BODY()

public:
    /**
     * Reports the dialogue's graph: every node with its runtime GUID, class, participant, text, actions and
     * conditions, plus the editor graph node, its pin ids and the links the pins currently hold. Read this
     * before editing: the ids it returns are the ids the other tools take.
     * @param DialoguePath Dialogue asset path, e.g. "/Game/Yarin/Data/Dialogues/ADS_ArenaBearTrial".
     * @return The graph. Warnings call out nodes missing from the editor graph and runtime links that no
     *   longer match the pins, which SetConnections repairs.
     */
    UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
    static FADSDialogueGraphInfo InspectGraph(const FString& DialoguePath);

    /**
     * Writes exact directed links between existing nodes, then rebuilds the runtime graph from the editor
     * graph the way the dialogue editor does on save. Links go through the AGS graph schema, so the
     * transition objects the runtime needs are created for you. Nodes are never created, moved or renamed.
     * The whole set is validated first; if one link is refused nothing is written at all.
     * @param DialoguePath Dialogue asset path.
     * @param Connections The links to write, in order. Each names a source and a target node by GUID or name.
     * @param Mode ReplaceFromNode clears the outgoing links of each source named here and leaves every other
     *   node alone, which is what gives one response exactly one next node. ReplaceAll rewires the whole
     *   graph. Add keeps every existing link.
     * @param bDryRun True validates and reports what would change without touching the asset.
     * @return What was added, what was removed and whether the asset was saved.
     */
    UFUNCTION(meta = (AICallable), Category = "ACF")
    static FADSDialogueEditReport SetConnections(const FString& DialoguePath, const TArray<FADSDialogueConnection>& Connections,
        EADSDialogueConnectionMode Mode, bool bDryRun);

    /**
     * Configures one node's instanced ActivationActions and ActivationConditions, for example a start-quest
     * action on the response that accepts a trial. Merge keeps the entries of other classes and replaces only
     * an entry of the same class, so calling it twice leaves one action, not two. Replace with an empty list
     * clears the array. Classes and property names come from AQSQuestToolset.ListClasses and DescribeClass.
     * Every class and every property is validated before anything is written.
     * @param DialoguePath Dialogue asset path.
     * @param Events The node to configure and what to put on it.
     * @param bDryRun True validates and reports the resulting arrays without touching the asset.
     * @return The node's actions and conditions after the edit.
     */
    UFUNCTION(meta = (AICallable), Category = "ACF")
    static FADSDialogueEditReport SetNodeEvents(const FString& DialoguePath, const FADSDialogueNodeEvents& Events, bool bDryRun);
};
