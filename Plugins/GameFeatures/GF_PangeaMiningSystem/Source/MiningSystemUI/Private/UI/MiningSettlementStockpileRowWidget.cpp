#include "UI/MiningSettlementStockpileRowWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

#include "Items/ACFItem.h"
#include "UI/MiningSettlementStockpileWidget.h"
#include "UI/MiningUIPresentation.h"

void UMiningSettlementStockpileRowWidget::InitializeRow(
	UMiningSettlementStockpileWidget* InOwnerWidget, TSubclassOf<UACFItem> InItemClass, int32 InCount, bool bInFromPlayerInventory, const FText& InLabel)
{
	OwnerWidget = InOwnerWidget;
	ItemClass = InItemClass;
	Count = InCount;
	bFromPlayerInventory = bInFromPlayerInventory;
	LabelText = InLabel;

	if (TransferButtonText != nullptr)
	{
		TransferButtonText->SetText(LabelText);
	}

	const UACFItem* const Item = ItemClass ? ItemClass->GetDefaultObject<UACFItem>() : nullptr;
	UTexture2D* const Icon = Item != nullptr ? Item->GetThumbnailImage() : nullptr;
	if (ItemIcon != nullptr && Icon != nullptr)
	{
		ItemIcon->SetBrushFromTexture(Icon);
		ItemIcon->SetDesiredSizeOverride(FVector2D(32.0));
		ItemIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UMiningSettlementStockpileRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
}

void UMiningSettlementStockpileRowWidget::BuildWidgetTree()
{
	if (WidgetTree == nullptr || TransferButton != nullptr)
	{
		return;
	}

	TransferButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("TransferButton"));
	FMiningUIPresentation::Button(TransferButton);
	WidgetTree->RootWidget = TransferButton;

	UHorizontalBox* const Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	CastChecked<UButtonSlot>(TransferButton->AddChild(Row))->SetHorizontalAlignment(HAlign_Fill);

	ItemIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ItemIcon"));
	ItemIcon->SetVisibility(ESlateVisibility::Collapsed);
	UHorizontalBoxSlot* const IconSlot = Row->AddChildToHorizontalBox(ItemIcon);
	IconSlot->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
	IconSlot->SetVerticalAlignment(VAlign_Center);

	TransferButtonText = FMiningUIPresentation::Text(WidgetTree, TEXT("TransferButtonText"));
	TransferButtonText->SetText(LabelText);
	UHorizontalBoxSlot* const TextSlot = Row->AddChildToHorizontalBox(TransferButtonText);
	TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TextSlot->SetVerticalAlignment(VAlign_Center);
	TransferButton->OnClicked.AddDynamic(this, &ThisClass::OnTransferClicked);
}

void UMiningSettlementStockpileRowWidget::OnTransferClicked()
{
	if (OwnerWidget != nullptr && ItemClass && Count > 0)
	{
		OwnerWidget->HandleTransferRequest(ItemClass, Count, bFromPlayerInventory);
	}
}
