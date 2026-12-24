#include "UI/PangeaCommandWheelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"

#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaCompanionCommandComponent.h"

void UPangeaCommandWheelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* const Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Canvas;

	const auto AddLabel = [this, Canvas](const FVector2D& Anchor, const int32 FontSize, UTextBlock*& OutText)
	{
		OutText = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = OutText->GetFont();
		Font.Size = FontSize;
		OutText->SetFont(Font);
		OutText->SetJustification(ETextJustify::Center);

		UBorder* const Border = WidgetTree->ConstructWidget<UBorder>();
		const float CornerRadius = 8.0f;
		Border->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.015f, 0.018f, 0.022f, 0.85f), CornerRadius, FLinearColor(0.5f, 0.5f, 0.5f, 0.6f), 1.5f));
		Border->SetPadding(FMargin(20.0f, 12.0f));
		Border->SetContent(OutText);

		UCanvasPanelSlot* const LabelSlot = Canvas->AddChildToCanvas(Border);
		LabelSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		LabelSlot->SetAlignment(FVector2D(0.5, 0.5));
		LabelSlot->SetPosition(FVector2D::ZeroVector);
		LabelSlot->SetAutoSize(true);
		return Border;
	};

	const FVector2D Anchors[] = { FVector2D(0.5, 0.1), FVector2D(0.88, 0.5), FVector2D(0.5, 0.9), FVector2D(0.12, 0.5) };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Anchors); ++Index)
	{
		UTextBlock* Text = nullptr;
		Entries.Add(AddLabel(Anchors[Index], 17, Text));
		Text->SetText(UPangeaCompanionCommandComponent::GetOrderText(static_cast<EPangeaCompanionOrder>(Index)));
	}

	UTextBlock* Middle = nullptr;
	AddLabel(FVector2D(0.5, 0.5), 14, Middle);
	RecipientText = Middle;

	SetVisibility(ESlateVisibility::HitTestInvisible);
	Canvas->SetVisibility(ESlateVisibility::Collapsed);
}

void UPangeaCommandWheelWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APlayerController* const Player = GetOwningPlayer();
	const UPangeaCompanionCommandComponent* const Commander =
		Player != nullptr ? Player->FindComponentByClass<UPangeaCompanionCommandComponent>() : nullptr;
	const bool bOpen = Commander != nullptr && Commander->IsWheelOpen();

	const float OpenSpeed = 9.0f;
	Openness = FMath::FInterpConstantTo(Openness, bOpen ? 1.0f : 0.0f, InDeltaTime, OpenSpeed);
	SetRenderOpacity(Openness);
	// Rounded outlines ignore the opacity, so the closed wheel has to go entirely. Only the content: this widget must keep ticking.
	WidgetTree->RootWidget->SetVisibility(Openness > 0.0f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	const float ClosedScale = 0.8f;
	SetRenderScale(FVector2D(FMath::Lerp(ClosedScale, 1.0f, Openness)));
	if (!bOpen)
	{
		return;
	}

	const APDDinosaurBase* const Recipient = Commander->GetRecipient();
	RecipientText->SetText(FText::Format(NSLOCTEXT("PangeaCompanions", "WheelRecipient", "{0}\n[Q] change"),
		Recipient != nullptr ? Recipient->GetCharacterName() : NSLOCTEXT("PangeaCompanions", "Everyone", "Everyone")));

	EPangeaCompanionOrder Pointed;
	const bool bPointing = Commander->GetPointedOrder(Pointed);
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const bool bPointedAt = bPointing && Index == static_cast<int32>(Pointed);
		const float PointedScale = 1.2f;
		Entries[Index]->SetRenderScale(FVector2D(bPointedAt ? PointedScale : 1.0f));
		// Values above one brighten the dark background into gold.
		Entries[Index]->SetBrushColor(bPointedAt ? FLinearColor(24.0f, 14.0f, 4.0f) : FLinearColor::White);
	}
}
