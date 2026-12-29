#include "Skills/PangeaSkillTreeLibrary.h"

#include "Components/CanvasPanelSlot.h"

#include "ACFSkillNodeWidget.h"
#include "ACFSkillTreeWidget.h"
#include "Graph/ACFBaseSkillNode.h"

void UPangeaSkillTreeLibrary::ArrangeByGraph(UACFSkillTreeWidget* const Widget, const float NodeSize)
{
	if (!IsValid(Widget))
	{
		UE_LOG(LogTemp, Warning, TEXT("ArrangeByGraph: no skill tree widget was given."));
		return;
	}

	const TMap<UACFBaseSkillNode*, UACFSkillNodeWidget*> Nodes = Widget->GetNodeToWidgetMap();
	FBox2D Bounds(ForceInit);
	for (const TPair<UACFBaseSkillNode*, UACFSkillNodeWidget*>& Node : Nodes)
	{
		Bounds += Node.Key->GetNodePosition();
	}

	const double Margin = 0.06;
	const FVector2D Size = FVector2D::Max(Bounds.GetSize(), FVector2D(1.0));
	for (const TPair<UACFBaseSkillNode*, UACFSkillNodeWidget*>& Node : Nodes)
	{
		UCanvasPanelSlot* const Slot = Node.Value != nullptr ? Cast<UCanvasPanelSlot>(Node.Value->Slot) : nullptr;
		if (Slot == nullptr)
		{
			continue;
		}

		// Anchors are shares of the canvas, so the tree fits every resolution.
		const FVector2D Place = FVector2D(Margin) + (Node.Key->GetNodePosition() - Bounds.Min) / Size * (1.0 - 2.0 * Margin);
		Slot->SetAnchors(FAnchors(static_cast<float>(Place.X), static_cast<float>(Place.Y)));
		Slot->SetPosition(FVector2D::ZeroVector);
		Slot->SetAlignment(FVector2D(0.5));
		Slot->SetSize(FVector2D(NodeSize));
	}
}
