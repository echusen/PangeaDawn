#include "PangeaGraphEditingLibrary.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"

#include "AGSAction.h"
#include "AGSGraph.h"
#include "AGSGraphNode.h"
#include "EdGraph_AGSGraph.h"
#include "EdNode_AGSGraphNode.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaGraphEditing, Log, All);

#define LOCTEXT_NAMESPACE "PangeaGraphEditingLibrary"

FGuid UPangeaGraphEditingLibrary::AddGraphNode(UAGSGraph* Graph, const TSubclassOf<UAGSGraphNode> NodeClass, const FVector2D Position)
{
	if (!IsValid(Graph) || NodeClass == nullptr || NodeClass->HasAnyClassFlags(CLASS_Abstract) || !NodeClass->IsChildOf(Graph->NodeType))
	{
		UE_LOG(LogPangeaGraphEditing, Error, TEXT("AddGraphNode: %s does not take nodes of class %s."), *GetPathNameSafe(Graph), *GetNameSafe(NodeClass));
		return FGuid();
	}

	const FScopedTransaction Transaction(LOCTEXT("AddGraphNode", "Add Graph Node"));
	Graph->Modify();

	if (Graph->EdGraph == nullptr)
	{
		// The schema class is private to the vendor module, so it is found by its name.
		UClass* const SchemaClass = FindObject<UClass>(nullptr, TEXT("/Script/AGSGraphEditor.AssetGraphSchema_AGSGraph"));
		if (SchemaClass == nullptr)
		{
			UE_LOG(LogPangeaGraphEditing, Error, TEXT("AddGraphNode: the schema of the AGS graph editor is missing."));
			return FGuid();
		}

		Graph->EdGraph = FBlueprintEditorUtils::CreateNewGraph(Graph, NAME_None, UEdGraph_AGSGraph::StaticClass(), SchemaClass);
		Graph->EdGraph->bAllowDeletion = false;
	}

	// Same steps as the New Node action of the AGS graph editor.
	UEdGraph& EdGraph = *Graph->EdGraph;
	EdGraph.Modify();
	UEdNode_AGSGraphNode* const EditorNode = NewObject<UEdNode_AGSGraphNode>(&EdGraph, NAME_None, RF_Transactional);
	UAGSGraphNode* const Node = NewObject<UAGSGraphNode>(EditorNode, NodeClass, NAME_None, RF_Transactional);
	EditorNode->AGSGraphNode = Node;
	Node->Graph = Graph;
	Node->InitializeNode();

	const bool bFromUI = false;
	const bool bSelectNewNode = false;
	EdGraph.AddNode(EditorNode, bFromUI, bSelectNewNode);
	EditorNode->CreateNewGuid();
	EditorNode->PostPlacedNewNode();
	EditorNode->AllocateDefaultPins();
	EditorNode->NodePosX = FMath::RoundToInt32(Position.X);
	EditorNode->NodePosY = FMath::RoundToInt32(Position.Y);
	RebuildRuntimeGraph(*Graph, EdGraph);

	return Node->GetNodeId();
}

bool UPangeaGraphEditingLibrary::ConnectGraphNodes(UAGSGraph* Graph, const FGuid& FromNodeId, const FGuid& ToNodeId)
{
	UEdGraph* const EdGraph = GetEditorGraph(Graph);
	if (EdGraph == nullptr)
	{
		return false;
	}

	UEdNode_AGSGraphNode* const FromNode = Cast<UEdNode_AGSGraphNode>(FindNodeById(*EdGraph, FromNodeId));
	UEdNode_AGSGraphNode* const ToNode = Cast<UEdNode_AGSGraphNode>(FindNodeById(*EdGraph, ToNodeId));
	if (FromNode == nullptr || ToNode == nullptr)
	{
		UE_LOG(LogPangeaGraphEditing,
			Error,
			TEXT("ConnectGraphNodes: node %s or %s not found in %s."),
			*FromNodeId.ToString(),
			*ToNodeId.ToString(),
			*Graph->GetPathName());
		return false;
	}

	if (FindEdgeNode(*FromNode, *ToNode) != nullptr)
	{
		return true;
	}

	UEdGraphPin* const OutputPin = FromNode->GetOutputPin();
	UEdGraphPin* const InputPin = ToNode->GetInputPin();
	const UEdGraphSchema* const Schema = EdGraph->GetSchema();
	if (OutputPin == nullptr || InputPin == nullptr || Schema == nullptr)
	{
		UE_LOG(LogPangeaGraphEditing, Error, TEXT("ConnectGraphNodes: missing pins or schema in %s."), *Graph->GetPathName());
		return false;
	}

	const FScopedTransaction Transaction(LOCTEXT("ConnectGraphNodes", "Connect Graph Nodes"));
	EdGraph->Modify();

	// The AGS schema inserts the edge node between the two pins, exactly as a drag in the graph editor does.
	if (!Schema->TryCreateConnection(OutputPin, InputPin))
	{
		UE_LOG(LogPangeaGraphEditing,
			Error,
			TEXT("ConnectGraphNodes: the schema refused %s -> %s in %s."),
			*FromNodeId.ToString(),
			*ToNodeId.ToString(),
			*Graph->GetPathName());
		return false;
	}

	FromNode->NodeConnectionListChanged();
	ToNode->NodeConnectionListChanged();
	RebuildRuntimeGraph(*Graph, *EdGraph);

	return true;
}

bool UPangeaGraphEditingLibrary::DisconnectGraphNodes(UAGSGraph* Graph, const FGuid& FromNodeId, const FGuid& ToNodeId)
{
	UEdGraph* const EdGraph = GetEditorGraph(Graph);
	if (EdGraph == nullptr)
	{
		return false;
	}

	UEdGraphNode* const FromNode = FindNodeById(*EdGraph, FromNodeId);
	UEdGraphNode* const ToNode = FindNodeById(*EdGraph, ToNodeId);
	if (FromNode == nullptr || ToNode == nullptr)
	{
		UE_LOG(LogPangeaGraphEditing,
			Error,
			TEXT("DisconnectGraphNodes: node %s or %s not found in %s."),
			*FromNodeId.ToString(),
			*ToNodeId.ToString(),
			*Graph->GetPathName());
		return false;
	}

	UEdGraphNode* const EdgeNode = FindEdgeNode(*FromNode, *ToNode);
	if (EdgeNode == nullptr)
	{
		return true;
	}

	const FScopedTransaction Transaction(LOCTEXT("DisconnectGraphNodes", "Disconnect Graph Nodes"));
	EdGraph->Modify();

	// Same steps as FAssetEditor_AGSGraph::DeleteSelectedNodes for a selected transition.
	EdgeNode->Modify();
	EdgeNode->DestroyNode();

	FromNode->NodeConnectionListChanged();
	ToNode->NodeConnectionListChanged();
	RebuildRuntimeGraph(*Graph, *EdGraph);

	return true;
}

UAGSAction* UPangeaGraphEditingLibrary::AddNodeAction(UAGSGraph* Graph, const FGuid& NodeId, const TSubclassOf<UAGSAction> ActionClass, const FName ListName)
{
	if (!IsValid(Graph) || ActionClass == nullptr)
	{
		UE_LOG(LogPangeaGraphEditing, Error, TEXT("AddNodeAction: no graph or no action class was given."));
		return nullptr;
	}

	UAGSGraphNode* const Node = FindRuntimeNodeById(*Graph, NodeId);
	const FArrayProperty* const ListProperty = Node != nullptr ? FindFProperty<FArrayProperty>(Node->GetClass(), ListName) : nullptr;
	const FObjectPropertyBase* const ElementProperty = ListProperty != nullptr ? CastField<FObjectPropertyBase>(ListProperty->Inner) : nullptr;
	if (ElementProperty == nullptr || !ActionClass->IsChildOf(ElementProperty->PropertyClass))
	{
		UE_LOG(LogPangeaGraphEditing,
			Error,
			TEXT("AddNodeAction: node %s in %s not found, or it has no %s list that takes %s."),
			*NodeId.ToString(),
			*Graph->GetPathName(),
			*ListName.ToString(),
			*ActionClass->GetName());
		return nullptr;
	}

	FScriptArrayHelper List(ListProperty, ListProperty->ContainerPtrToValuePtr<void>(Node));
	for (int32 Index = 0; Index < List.Num(); ++Index)
	{
		UObject* const Existing = ElementProperty->GetObjectPropertyValue(List.GetRawPtr(Index));
		if (IsValid(Existing) && Existing->GetClass() == ActionClass)
		{
			return CastChecked<UAGSAction>(Existing);
		}
	}

	const FScopedTransaction Transaction(LOCTEXT("AddNodeAction", "Add Graph Node Action"));
	Node->Modify();

	// Instanced actions are owned by their node, the same outer the details panel uses.
	UAGSAction* const Action = NewObject<UAGSAction>(Node, ActionClass, NAME_None, RF_Transactional);
	const int32 NewIndex = List.AddValue();
	ElementProperty->SetObjectPropertyValue(List.GetRawPtr(NewIndex), Action);
	Graph->MarkPackageDirty();

	return Action;
}

UAGSGraphNode* UPangeaGraphEditingLibrary::FindRuntimeNodeById(const UAGSGraph& Graph, const FGuid& NodeId)
{
	for (UAGSGraphNode* const Node : Graph.GetAllNodes())
	{
		if (IsValid(Node) && Node->GetNodeId() == NodeId)
		{
			return Node;
		}
	}

	return nullptr;
}

UEdGraph* UPangeaGraphEditingLibrary::GetEditorGraph(const UAGSGraph* Graph)
{
	if (!IsValid(Graph))
	{
		UE_LOG(LogPangeaGraphEditing, Error, TEXT("No graph asset was given."));
		return nullptr;
	}

	UEdGraph* const EdGraph = Graph->EdGraph;
	if (!IsValid(EdGraph))
	{
		UE_LOG(LogPangeaGraphEditing, Error, TEXT("%s has no editor graph; open it once in its editor first."), *Graph->GetPathName());
		return nullptr;
	}

	return EdGraph;
}

UEdGraphNode* UPangeaGraphEditingLibrary::FindNodeById(const UEdGraph& EdGraph, const FGuid& NodeId)
{
	for (UEdGraphNode* const Node : EdGraph.Nodes)
	{
		const UEdNode_AGSGraphNode* const AGSNode = Cast<UEdNode_AGSGraphNode>(Node);
		if (AGSNode != nullptr && IsValid(AGSNode->AGSGraphNode) && AGSNode->AGSGraphNode->GetNodeId() == NodeId)
		{
			return Node;
		}
	}

	return nullptr;
}

UEdGraphNode* UPangeaGraphEditingLibrary::FindEdgeNode(const UEdGraphNode& FromNode, const UEdGraphNode& ToNode)
{
	// Transitions are separate edge nodes: From.Out -> Edge.In, Edge.Out -> To.In. The edge class is not exported
	// by the vendor module, so walk the pins instead of casting to it.
	for (const UEdGraphPin* const FromPin : FromNode.Pins)
	{
		if (FromPin != nullptr && FromPin->Direction == EGPD_Output)
		{
			for (const UEdGraphPin* const EdgeInputPin : FromPin->LinkedTo)
			{
				UEdGraphNode* const EdgeNode = EdgeInputPin != nullptr ? EdgeInputPin->GetOwningNode() : nullptr;
				if (EdgeNode != nullptr && EdgeLeadsTo(*EdgeNode, ToNode))
				{
					return EdgeNode;
				}
			}
		}
	}

	return nullptr;
}

bool UPangeaGraphEditingLibrary::EdgeLeadsTo(const UEdGraphNode& EdgeNode, const UEdGraphNode& TargetNode)
{
	for (const UEdGraphPin* const EdgePin : EdgeNode.Pins)
	{
		if (EdgePin != nullptr && EdgePin->Direction == EGPD_Output)
		{
			for (const UEdGraphPin* const TargetPin : EdgePin->LinkedTo)
			{
				if (TargetPin != nullptr && TargetPin->GetOwningNode() == &TargetNode)
				{
					return true;
				}
			}
		}
	}

	return false;
}

void UPangeaGraphEditingLibrary::RebuildRuntimeGraph(UAGSGraph& Graph, UEdGraph& EdGraph)
{
	// Same call the AGS asset editor makes on save; it regenerates ChildrenNodes/ParentNodes/Edges from the editor graph.
	if (UEdGraph_AGSGraph* const AGSEdGraph = Cast<UEdGraph_AGSGraph>(&EdGraph))
	{
		AGSEdGraph->RebuildAGSGraph();
	}

	EdGraph.NotifyGraphChanged();
	Graph.MarkPackageDirty();
}

#undef LOCTEXT_NAMESPACE
