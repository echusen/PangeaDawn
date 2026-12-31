#include "UI/MiningSettlementStockpileWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"

#include "Actors/MiningSettlementStockpileActor.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/ACFStorageComponent.h"
#include "Items/ACFItem.h"
#include "Settings/PangeaMiningSettings.h"
#include "UI/MiningSettlementStockpileRowWidget.h"
#include "UI/MiningUIPresentation.h"

void UMiningSettlementStockpileWidget::InitializeFromStockpile(AMiningSettlementStockpileActor* InStockpileActor, APawn* InInteractingPawn)
{
	StockpileActor = InStockpileActor;
	InteractingPawn = InInteractingPawn;

	if (UANSNavPageWidget* Page = GetTypedOuter<UANSNavPageWidget>())
	{
		Page->OnActivated().RemoveAll(this);
		Page->OnActivated().AddWeakLambda(this,
			[this]()
		{
			if (!IsValid(StockpileActor))
			{
				FMiningUIPresentation::Close(this);
				return;
			}

			RefreshUI();
		});

		Page->OnDeactivated().RemoveAll(this);
		Page->OnDeactivated().AddWeakLambda(this, [this]() {});
	}

	RefreshUI();
}

void UMiningSettlementStockpileWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
	RefreshUI();
}

void UMiningSettlementStockpileWidget::BuildWidgetTree()
{
	if (WidgetTree == nullptr || RootBox != nullptr)
	{
		return;
	}

	RootBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RootBox"));
	FMiningUIPresentation::ScrollContent(WidgetTree, FMiningUIPresentation::Screen(WidgetTree, 880.0f), RootBox);

	auto AddText = [this](const TCHAR* Name, int32 FontSize) -> UTextBlock*
	{
		UTextBlock* TextBlock = FMiningUIPresentation::Text(WidgetTree, Name, FontSize);
		TextBlock->SetAutoWrapText(true);
		FSlateFontInfo FontInfo = TextBlock->GetFont();
		FontInfo.Size = FontSize;
		TextBlock->SetFont(FontInfo);
		if (UVerticalBoxSlot* VerticalBoxSlot = RootBox->AddChildToVerticalBox(TextBlock))
		{
			VerticalBoxSlot->SetPadding(FMargin(8.0f));
		}

		return TextBlock;
	};

	auto AddBox = [this](const TCHAR* Name) -> UVerticalBox*
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), Name);
		if (UVerticalBoxSlot* VerticalBoxSlot = RootBox->AddChildToVerticalBox(Box))
		{
			VerticalBoxSlot->SetPadding(FMargin(8.0f, 4.0f));
		}

		return Box;
	};

	TitleText = AddText(TEXT("TitleText"), 28);
	StatusText = AddText(TEXT("StatusText"), 18);
	PlayerInventoryTitleText = AddText(TEXT("PlayerInventoryTitleText"), 22);
	PlayerItemsBox = AddBox(TEXT("PlayerItemsBox"));
	StockpileInventoryTitleText = AddText(TEXT("StockpileInventoryTitleText"), 22);
	StockpileItemsBox = AddBox(TEXT("StockpileItemsBox"));

	// Keep deposit and withdrawal choices side by side, rather than pushing
	// the stockpile below a potentially long player inventory.
	UHorizontalBox* Inventories = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Inventories"));
	RootBox->AddChildToVerticalBox(Inventories);
	auto AddInventoryColumn = [this, Inventories](const TCHAR* Name, UTextBlock* Heading, UVerticalBox* Items)
	{
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), Name);
		UHorizontalBoxSlot* ColumnSlot = Inventories->AddChildToHorizontalBox(FMiningUIPresentation::Card(WidgetTree, Column));
		ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ColumnSlot->SetPadding(FMargin(8.f));
		Heading->RemoveFromParent();
		Column->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
		Items->RemoveFromParent();
		USizeBox* ListBounds = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ListBounds->SetHeightOverride(340.f);
		UScrollBox* ListScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
		ListBounds->SetContent(ListScroll);
		ListScroll->AddChild(Items);
		Column->AddChildToVerticalBox(ListBounds);
	};

	AddInventoryColumn(TEXT("PlayerInventoryColumn"), PlayerInventoryTitleText, PlayerItemsBox);
	AddInventoryColumn(TEXT("StockpileColumn"), StockpileInventoryTitleText, StockpileItemsBox);

	CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("CloseButton"));
	FMiningUIPresentation::Button(CloseButton);
	CloseButtonText = FMiningUIPresentation::ButtonLabel(WidgetTree, TEXT("CloseButtonText"));
	CloseButtonText->SetText(GetDefault<UPangeaMiningSettings>()->CloseButtonText);
	CloseButton->AddChild(CloseButtonText);
	if (UVerticalBoxSlot* VerticalBoxSlot = RootBox->AddChildToVerticalBox(CloseButton))
	{
		VerticalBoxSlot->SetPadding(FMargin(8.0f, 8.0f));
	}

	if (CloseButton != nullptr)
	{
		CloseButton->OnClicked.AddDynamic(this, &ThisClass::OnCloseClicked);
	}
}

void UMiningSettlementStockpileWidget::RefreshUI()
{
	if (TitleText == nullptr || StatusText == nullptr || PlayerInventoryTitleText == nullptr || PlayerItemsBox == nullptr
		|| StockpileInventoryTitleText == nullptr || StockpileItemsBox == nullptr)
	{
		return;
	}

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	TitleText->SetText(Settings->StockpileTitleText);
	StatusText->SetText(BuildStatusText());
	PlayerInventoryTitleText->SetText(Settings->PlayerColumnText);
	StockpileInventoryTitleText->SetText(Settings->StockpileColumnText);

	PlayerItemsBox->ClearChildren();
	StockpileItemsBox->ClearChildren();

	if (UACFInventoryComponent* InventoryComponent = InteractingPawn != nullptr ? InteractingPawn->FindComponentByClass<UACFInventoryComponent>() : nullptr)
	{
		RebuildSection(PlayerItemsBox, InventoryComponent->GetInventory(), true);
	}

	if (IsValid(StockpileActor) && StockpileActor->StorageComponent != nullptr)
	{
		RebuildSection(StockpileItemsBox, StockpileActor->StorageComponent->GetInventory(), false);
	}
}

void UMiningSettlementStockpileWidget::RebuildSection(UVerticalBox* Container, const TArray<FInventoryItem>& Items, bool bFromPlayerInventory)
{
	if (WidgetTree == nullptr || Container == nullptr)
	{
		return;
	}

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();

	if (Items.IsEmpty())
	{
		UTextBlock* const EmptyText = FMiningUIPresentation::Text(WidgetTree, bFromPlayerInventory ? TEXT("EmptyPlayerText") : TEXT("EmptyStockpileText"));
		EmptyText->SetText(Settings->NoItemsText);
		if (UVerticalBoxSlot* VerticalBoxSlot = Container->AddChildToVerticalBox(EmptyText))
		{
			VerticalBoxSlot->SetPadding(FMargin(4.0f));
		}

		return;
	}

	for (const FInventoryItem& Item : Items)
	{
		if (!Item.ItemClass || Item.Count <= 0)
		{
			continue;
		}

		const FText ItemName = Item.ItemClass->GetDefaultObject<UACFItem>() != nullptr
			? Item.ItemClass->GetDefaultObject<UACFItem>()->GetItemName()
			: FText::FromString(Item.ItemClass->GetName());
		const FText Label = FText::FormatNamed(bFromPlayerInventory ? Settings->DepositButtonText : Settings->WithdrawButtonText,
			TEXT("Item"),
			ItemName,
			TEXT("Count"),
			FText::AsNumber(Item.Count));

		UMiningSettlementStockpileRowWidget* const RowWidget =
			CreateWidget<UMiningSettlementStockpileRowWidget>(GetOwningPlayer(), UMiningSettlementStockpileRowWidget::StaticClass());
		if (RowWidget == nullptr)
		{
			continue;
		}

		RowWidget->InitializeRow(this, Item.ItemClass, Item.Count, bFromPlayerInventory, Label);
		if (UVerticalBoxSlot* VerticalBoxSlot = Container->AddChildToVerticalBox(RowWidget))
		{
			VerticalBoxSlot->SetPadding(FMargin(4.0f, 2.0f));
		}
	}
}

FText UMiningSettlementStockpileWidget::BuildStatusText() const
{
	if (!IsValid(StockpileActor) || StockpileActor->StorageComponent == nullptr)
	{
		return NSLOCTEXT("PangeaMining", "NoStockpile", "No stockpile storage.");
	}

	int32 StoredCount = 0;

	for (const FInventoryItem& Item : StockpileActor->StorageComponent->GetInventory())
	{
		StoredCount += Item.Count;
	}

	return FText::FormatNamed(GetDefault<UPangeaMiningSettings>()->StockpileCountText, TEXT("Count"), FText::AsNumber(StoredCount));
}

void UMiningSettlementStockpileWidget::CloseMenu()
{
	if (IsValid(StockpileActor))
	{
		StockpileActor->ClearActiveStockpileWidget(this);
	}

	FMiningUIPresentation::Close(this);
}

void UMiningSettlementStockpileWidget::HandleTransferRequest(TSubclassOf<UACFItem> ItemClass, int32 Count, bool bFromPlayerInventory)
{
	if (!IsValid(StockpileActor) || InteractingPawn == nullptr || !ItemClass || Count <= 0)
	{
		return;
	}

	if (bFromPlayerInventory)
	{
		StockpileActor->ServerTransferItemFromPawn(InteractingPawn, ItemClass, Count);
	}
	else
	{
		StockpileActor->ServerTransferItemToPawn(InteractingPawn, ItemClass, Count);
	}

	RefreshUI();
}

void UMiningSettlementStockpileWidget::OnCloseClicked()
{
	CloseMenu();
}
