#include "UI/PangeaCommandWheelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"

#include "AUTUIFunctionLibrary.h"
#include "AUTUIStyleTags.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Widgets/AUTTextBlock.h"

void UPangeaCommandWheelWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* const Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Canvas;

	FAUTButtonStyle Plate;
	if (UAUTUIFunctionLibrary::TryGetButtonStyle(FAUTStyleTag::UIStyle_Button_Default, Plate))
	{
		IdleBrush = Plate.ButtonStyle.Normal;
	}

	if (UAUTUIFunctionLibrary::TryGetButtonStyle(FAUTStyleTag::UIStyle_Button_Framed, Plate))
	{
		PointedBrush = Plate.ButtonStyle.Normal;
	}

	FSlateBrush MiddleBrush;
	UAUTUIFunctionLibrary::TryGetBackgroundStyle(FAUTStyleTag::UIStyle_Background_ItemSlot, MiddleBrush);

	const auto AddLabel = [this, Canvas](const FVector2D& Anchor, const FSlateBrush& Brush, const FGameplayTag& TextStyle, const int32 FontSize, UTextBlock*& OutText)
	{
		UAUTTextBlock* const Text = WidgetTree->ConstructWidget<UAUTTextBlock>();
		Text->SetStyle(TextStyle);
		Text->SetFontSize(FontSize);
		Text->SetJustification(ETextJustify::Center);
		OutText = Text;

		UBorder* const Border = WidgetTree->ConstructWidget<UBorder>();
		Border->SetBrush(Brush);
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
		Entries.Add(AddLabel(Anchors[Index], IdleBrush, FAUTStyleTag::UIStyle_Text_BigOutline, 16, Text));
		Text->SetText(UPangeaCompanionCommandComponent::GetOrderText(static_cast<EPangeaCompanionOrder>(Index)));
	}

	UTextBlock* Middle = nullptr;
	AddLabel(FVector2D(0.5, 0.5), MiddleBrush, FAUTStyleTag::UIStyle_Text_Default, 14, Middle);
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
		Entries[Index]->SetBrush(bPointedAt ? PointedBrush : IdleBrush);
	}
}
