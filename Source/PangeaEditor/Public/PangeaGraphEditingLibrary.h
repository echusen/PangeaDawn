#pragma once

#include "CoreMinimal.h"

#include "Kismet/BlueprintFunctionLibrary.h"

#include "PangeaGraphEditingLibrary.generated.h"

class UAGSAction;
class UAGSGraph;
class UAGSGraphNode;
class UEdGraph;
class UEdGraphNode;

/**
 * Editor utilities that rewire AGS graph assets (ADS dialogues, AQS quests) by node GUID.
 *
 * The ADS screenplay importer always joins every player answer to the same following line, so a dialogue
 * where each answer gets its own reply cannot be imported directly. These functions reconnect nodes through
 * the vendor graph schema (the same path the dialogue editor uses when you drag a link) and then rebuild the
 * runtime graph, so the result matches a hand-wired dialogue. Node GUIDs are the [Node:GUID] values shown by
 * ADSDialogueToolset.ExportText. The caller saves the asset afterwards.
 */
UCLASS()
class PANGEAEDITOR_API UPangeaGraphEditingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Adds a node to a graph asset, for example a skill to a skill tree, and rebuilds the runtime graph.
	 * @param Graph      The graph asset to edit. A new asset gets its editor graph here.
	 * @param NodeClass  Class of the node to add. It must fit the graph.
	 * @param Position   Place in the graph editor. Y points down.
	 * @return GUID of the new node, or an invalid GUID when nothing was added.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Graph Editing")
	static FGuid AddGraphNode(UAGSGraph* Graph, TSubclassOf<UAGSGraphNode> NodeClass, FVector2D Position);

	/**
	 * Adds a transition from one node to another and rebuilds the runtime graph.
	 * @param Graph       The dialogue or quest asset to edit.
	 * @param FromNodeId  GUID of the node the transition starts from.
	 * @param ToNodeId    GUID of the node the transition leads to.
	 * @return True when the link exists afterwards (already linked counts as success).
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Graph Editing")
	static bool ConnectGraphNodes(UAGSGraph* Graph, const FGuid& FromNodeId, const FGuid& ToNodeId);

	/**
	 * Removes the transition from one node to another and rebuilds the runtime graph.
	 * @param Graph       The dialogue or quest asset to edit.
	 * @param FromNodeId  GUID of the node the transition starts from.
	 * @param ToNodeId    GUID of the node the transition leads to.
	 * @return True when no such link exists afterwards (not linked counts as success).
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Graph Editing")
	static bool DisconnectGraphNodes(UAGSGraph* Graph, const FGuid& FromNodeId, const FGuid& ToNodeId);

	/**
	 * Adds an action to a node's action list (for example a dialogue line's or answer's ActivationActions) and
	 * returns it so its properties can be set. When the list already holds an action of exactly that class, that
	 * action is returned instead, so calling this twice does not add a duplicate.
	 * @param Graph         The dialogue or quest asset to edit.
	 * @param NodeId        GUID of the node (the [Node:GUID] value from ADSDialogueToolset.ExportText).
	 * @param ActionClass   Class of the action to add.
	 * @param ListName      Name of the node's action array property, ActivationActions by default.
	 * @return The new or existing action, or null when the node or list was not found.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Graph Editing", meta = (DeterminesOutputType = "ActionClass"))
	static UAGSAction* AddNodeAction(UAGSGraph* Graph, const FGuid& NodeId, TSubclassOf<UAGSAction> ActionClass, FName ListName = TEXT("ActivationActions"));

private:
	/** Finds the runtime node with the given GUID. */
	static UAGSGraphNode* FindRuntimeNodeById(const UAGSGraph& Graph, const FGuid& NodeId);

	/** Returns the editor graph of an AGS asset, logging why when it is missing. */
	static UEdGraph* GetEditorGraph(const UAGSGraph* Graph);

	/** Finds the editor node that owns the runtime node with the given GUID. */
	static UEdGraphNode* FindNodeById(const UEdGraph& EdGraph, const FGuid& NodeId);

	/** Finds the edge node linking From to To, or nullptr when they are not linked. */
	static UEdGraphNode* FindEdgeNode(const UEdGraphNode& FromNode, const UEdGraphNode& ToNode);

	/** True when the given edge node's output is linked to TargetNode. */
	static bool EdgeLeadsTo(const UEdGraphNode& EdgeNode, const UEdGraphNode& TargetNode);

	/** Regenerates the runtime nodes/edges from the editor graph and marks the asset dirty. */
	static void RebuildRuntimeGraph(UAGSGraph& Graph, UEdGraph& EdGraph);
};
