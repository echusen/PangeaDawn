#include "UI/MiningSiteChestWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"

#include "Actors/MiningSiteChestActor.h"
#include "Components/ACFStorageComponent.h"
#include "Items/ACFItem.h"
#include "Settings/PangeaMiningSettings.h"
#include "UI/MiningUIPresentation.h"

void UMiningSiteChestWidget::InitializeFromChest(AMiningSiteChestActor* InChestActor, APawn* InInteractingPawn)
{
	ChestActor = InChestActor;
	InteractingPawn = InInteractingPawn;

	if (UANSNavPageWidget* Page = GetTypedOuter<UANSNavPageWidget>())
	{
		Page->OnActivated().RemoveAll(this);
		Page->OnActivated().AddWeakLambda(this,
			[this]()
		{
			if (!IsValid(ChestActor))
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

void UMiningSiteChestWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
	RefreshUI();
}

void UMiningSiteChestWidget::BuildWidgetTree()
{
	if (WidgetTree == nullptr || RootBox != nullptr)
	{
		return;
	}

	RootBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RootBox"));
	FMiningUIPresentation::ScrollContent(WidgetTree, FMiningUIPresentation::Screen(WidgetTree), RootBox);

	auto AddText = [this](const TCHAR* Name, int32 FontSize) -> UTextBlock*
	{
		UTextBlock* TextBlock = FMiningUIPresentation::Text(WidgetTree, Name, FontSize);
		TextBlock->SetAutoWrapText(true);
		FSlateFontInfo FontInfo = TextBlock->GetFont();
		FontInfo.Size = FontSize;
		TextBlock->SetFont(FontInfo);
		if (UVerticalBoxSlot* Slot = RootBox->AddChildToVerticalBox(TextBlock))
		{
			Slot->SetPadding(FMargin(8.0f));
		}

		return TextBlock;
	};

	auto AddButton =
		[this](const TCHAR* ButtonName, const TCHAR* TextName, const FText& Label, TObjectPtr<UButton>& OutButton, TObjectPtr<UTextBlock>& OutText) -> void
	{
		OutButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
		FMiningUIPresentation::Button(OutButton);
		OutText = FMiningUIPresentation::ButtonLabel(WidgetTree, TextName);
		OutText->SetText(Label);
		OutButton->AddChild(OutText);
		if (UVerticalBoxSlot* Slot = RootBox->AddChildToVerticalBox(OutButton))
		{
			Slot->SetPadding(FMargin(8.0f, 4.0f));
		}
	};

	TitleText = AddText(TEXT("TitleText"), 28);
	StatusText = FMiningUIPresentation::Text(WidgetTree, TEXT("StatusText"));
	RootBox->AddChildToVerticalBox(FMiningUIPresentation::Card(WidgetTree, StatusText))->SetPadding(FMargin(8.0f));

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	AddButton(TEXT("WithdrawAllButton"), TEXT("WithdrawAllButtonText"), Settings->WithdrawAllButtonText, WithdrawAllButton, WithdrawAllButtonText);
	AddButton(TEXT("CloseButton"), TEXT("CloseButtonText"), Settings->CloseButtonText, CloseButton, CloseButtonText);

	if (WithdrawAllButton != nullptr)
	{
		WithdrawAllButton->OnClicked.AddDynamic(this, &ThisClass::OnWithdrawAllClicked);
	}

	if (CloseButton != nullptr)
	{
		CloseButton->OnClicked.AddDynamic(this, &ThisClass::OnCloseClicked);
	}
}

void UMiningSiteChestWidget::RefreshUI()
{
	if (TitleText == nullptr || StatusText == nullptr)
	{
		return;
	}

	TitleText->SetText(GetDefault<UPangeaMiningSettings>()->ChestTitleText);
	StatusText->SetText(BuildStatusText());
}

FText UMiningSiteChestWidget::BuildStatusText() const
{
	if (!IsValid(ChestActor) || ChestActor->StorageComponent == nullptr)
	{
		return NSLOCTEXT("PangeaMining", "NoChest", "No chest storage.");
	}

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	const TArray<FInventoryItem> Items = ChestActor->StorageComponent->GetInventory();
	if (Items.IsEmpty())
	{
		return Settings->ChestEmptyText;
	}

	TArray<FText> Parts;
	Parts.Reserve(Items.Num());

	for (const FInventoryItem& Item : Items)
	{
		FText ItemName = Item.ItemClass ? FText::FromString(Item.ItemClass->GetName()) : NSLOCTEXT("PangeaMining", "UnknownItem", "Unknown");

		if (Item.ItemClass)
		{
			if (const UACFItem* DefaultItem = Item.ItemClass->GetDefaultObject<UACFItem>())
			{
				ItemName = DefaultItem->GetItemName();
			}
		}

		Parts.Add(FText::FormatNamed(Settings->ChestItemText, TEXT("Item"), ItemName, TEXT("Count"), FText::AsNumber(Item.Count)));
	}

	return FText::FormatNamed(Settings->ChestContentsText, TEXT("Items"), FText::Join(FText::FromString(TEXT("\n")), Parts));
}

void UMiningSiteChestWidget::CloseMenu()
{
	if (IsValid(ChestActor))
	{
		ChestActor->ClearActiveChestWidget(this);
	}

	FMiningUIPresentation::Close(this);
}

void UMiningSiteChestWidget::OnWithdrawAllClicked()
{
	if (IsValid(ChestActor))
	{
		ChestActor->ServerWithdrawAllToPawn(InteractingPawn);
	}

	RefreshUI();
}

void UMiningSiteChestWidget::OnCloseClicked()
{
	CloseMenu();
}
