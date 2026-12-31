#include "UI/MiningSiteMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

#include "Actors/MiningSiteActor.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/MiningSiteComponent.h"
#include "Items/ACFItem.h"
#include "Settings/PangeaMiningSettings.h"
#include "UI/MiningUIPresentation.h"

namespace MiningSiteMenuWidgetHelpers
{
TAutoConsoleVariable<bool> CVarShowDebugButtons(
	TEXT("Pangea.Mining.ShowDebugButtons"), false, TEXT("Shows the sync and advance-day buttons in the mining site menu."));

/** Lists what each item of a cost needs and how much of it the inventory that pays has. */
FText BuildCostLines(const AMiningSiteActor& Site, const APawn* InteractingPawn, const TArray<FMiningItemQuantity>& Cost, const TCHAR* Separator)
{
	const AActor* const Payer = Site.SettlementResourceActor != nullptr ? Site.SettlementResourceActor.Get() : static_cast<const AActor*>(InteractingPawn);
	const UACFInventoryComponent* const Inventory = Payer != nullptr ? Payer->FindComponentByClass<UACFInventoryComponent>() : nullptr;
	const FText& Pattern = GetDefault<UPangeaMiningSettings>()->CostItemText;
	TArray<FText> Lines;
	Lines.Reserve(Cost.Num());

	for (const FMiningItemQuantity& Entry : Cost)
	{
		UClass* const ItemClass = Entry.ItemClass.Get();
		const UACFItem* const Item = ItemClass != nullptr ? Cast<UACFItem>(ItemClass->GetDefaultObject()) : nullptr;
		const FText ItemName = Item != nullptr ? Item->GetItemName() : FText::FromString(GetNameSafe(ItemClass));
		const int32 Available = Inventory != nullptr && Item != nullptr ? Inventory->GetTotalCountOfItemsByClass(ItemClass) : 0;
		Lines.Add(FText::FormatNamed(
			Pattern, TEXT("Item"), ItemName, TEXT("Available"), FText::AsNumber(Available), TEXT("Needed"), FText::AsNumber(Entry.Quantity)));
	}

	return FText::Join(FText::FromString(Separator), Lines);
}
} // namespace MiningSiteMenuWidgetHelpers

void UMiningSiteMenuWidget::InitializeFromSite(AMiningSiteActor* InSiteActor, APawn* InInteractingPawn)
{
	SiteActor = InSiteActor;
	InteractingPawn = InInteractingPawn;

	if (UANSNavPageWidget* Page = GetTypedOuter<UANSNavPageWidget>())
	{
		Page->OnActivated().RemoveAll(this);
		Page->OnActivated().AddWeakLambda(this,
			[this]()
		{
			if (!IsValid(SiteActor))
			{
				FMiningUIPresentation::Close(this);
				return;
			}

			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &ThisClass::HandleRefreshTick, 0.25f, true);
			}

			RefreshUI();
		});
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &ThisClass::HandleRefreshTick, 0.25f, true);
		}

		Page->OnDeactivated().RemoveAll(this);
		Page->OnDeactivated().AddWeakLambda(this,
			[this]()
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(RefreshTimerHandle);
			}
		});
	}

	RefreshUI();
}

void UMiningSiteMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
	RefreshUI();
}

void UMiningSiteMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(RefreshTimerHandle, this, &ThisClass::HandleRefreshTick, 0.25f, true);
	}
}

void UMiningSiteMenuWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}

	if (IsValid(SiteActor))
	{
		SiteActor->ClearActiveMenuWidget(this);
	}

	Super::NativeDestruct();
}

void UMiningSiteMenuWidget::BuildWidgetTree()
{
	if (WidgetTree == nullptr || RootBorder != nullptr)
	{
		return;
	}

	RootBorder = FMiningUIPresentation::Screen(WidgetTree);

	RootBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RootBox"));
	FMiningUIPresentation::ScrollContent(WidgetTree, CastChecked<UAUTBorder>(RootBorder), RootBox);

	// The box that takes the next text or button. Cards group what belongs together.
	UVerticalBox* TargetBox = RootBox;
	const auto StartCard = [this, &TargetBox]()
	{
		TargetBox = WidgetTree->ConstructWidget<UVerticalBox>();
		RootBox->AddChildToVerticalBox(FMiningUIPresentation::Card(WidgetTree, TargetBox))->SetPadding(FMargin(8.0f, 5.0f));
	};

	auto AddText = [this, &TargetBox](const TCHAR* Name, int32 FontSize) -> UTextBlock*
	{
		UTextBlock* TextBlock = FMiningUIPresentation::Text(WidgetTree, Name, FontSize);
		TextBlock->SetAutoWrapText(true);
		FSlateFontInfo FontInfo = TextBlock->GetFont();
		FontInfo.Size = FontSize;
		TextBlock->SetFont(FontInfo);
		if (UVerticalBoxSlot* Slot = TargetBox->AddChildToVerticalBox(TextBlock))
		{
			Slot->SetPadding(FMargin(8.0f, 4.0f));
		}

		return TextBlock;
	};

	auto AddButton =
		[this, &TargetBox](const TCHAR* ButtonName, const TCHAR* TextName, const FText& Label, TObjectPtr<UButton>& OutButton, TObjectPtr<UTextBlock>& OutText) -> void
	{
		OutButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
		FMiningUIPresentation::Button(OutButton);
		OutText = FMiningUIPresentation::ButtonLabel(WidgetTree, TextName);
		OutText->SetText(Label);
		OutButton->AddChild(OutText);
		if (UVerticalBoxSlot* Slot = TargetBox->AddChildToVerticalBox(OutButton))
		{
			Slot->SetPadding(FMargin(8.0f, 4.0f));
		}
	};

	TitleText = AddText(TEXT("TitleText"), 28);
	HintText = AddText(TEXT("HintText"), 16);
	StartCard();
	StatusText = AddText(TEXT("StatusText"), 18);
	StartCard();
	CostText = AddText(TEXT("CostText"), 18);

	// RefreshUI fills in the labels that depend on the mine.
	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	AddButton(TEXT("UpgradeButton"), TEXT("UpgradeButtonText"), FText::GetEmpty(), UpgradeButton, UpgradeButtonText);
	StartCard();
	AddButton(TEXT("RecruitWorkerButton"), TEXT("RecruitWorkerButtonText"), FText::GetEmpty(), RecruitWorkerButton, RecruitWorkerButtonText);
	RecruitWorkerButton->OnClicked.AddDynamic(this, &ThisClass::OnRecruitWorkerClicked);
	CreatureText = AddText(TEXT("CreatureText"), 18);
	AddButton(TEXT("CreatureButton"), TEXT("CreatureButtonText"), FText::GetEmpty(), CreatureButton, CreatureButtonText);
	CreatureButton->OnClicked.AddDynamic(this, &ThisClass::OnCreatureClicked);
	AddButton(TEXT("NextCreatureButton"), TEXT("NextCreatureButtonText"), Settings->NextCreatureText, NextCreatureButton, NextCreatureButtonText);
	NextCreatureButton->OnClicked.AddDynamic(this, &ThisClass::OnNextCreatureClicked);
	TargetBox = RootBox;
	AddButton(TEXT("SyncProductionButton"),
		TEXT("SyncProductionButtonText"),
		FText::FromString(TEXT("Sync Production")),
		SyncProductionButton,
		SyncProductionButtonText);
	AddButton(TEXT("AdvanceDayButton"), TEXT("AdvanceDayButtonText"), FText::FromString(TEXT("Advance Day")), AdvanceDayButton, AdvanceDayButtonText);
	AddButton(TEXT("CloseButton"), TEXT("CloseButtonText"), Settings->CloseButtonText, CloseButton, CloseButtonText);

	if (UpgradeButton != nullptr)
	{
		UpgradeButton->OnClicked.AddDynamic(this, &ThisClass::OnUpgradeClicked);
	}

	if (SyncProductionButton != nullptr)
	{
		SyncProductionButton->OnClicked.AddDynamic(this, &ThisClass::OnSyncProductionClicked);
	}

	if (AdvanceDayButton != nullptr)
	{
		AdvanceDayButton->OnClicked.AddDynamic(this, &ThisClass::OnAdvanceDayClicked);
	}

	if (CloseButton != nullptr)
	{
		CloseButton->OnClicked.AddDynamic(this, &ThisClass::OnCloseClicked);
	}
}

void UMiningSiteMenuWidget::RefreshUI()
{
	if (TitleText == nullptr || HintText == nullptr || StatusText == nullptr || CostText == nullptr)
	{
		return;
	}

	const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	const int32 CurrentLevel = SiteComponent != nullptr ? SiteComponent->GetCurrentLevel() : INDEX_NONE;

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	TitleText->SetText(FText::FormatNamed(Settings->MineTitleText, TEXT("Level"), FText::AsNumber(FMath::Max(0, CurrentLevel))));
	HintText->SetText(BuildHintText());
	StatusText->SetText(BuildStatusText());
	CostText->SetText(BuildCostText());
	UpdateActionLabels();
	RefreshCreature();

	if (RecruitWorkerButtonText != nullptr)
	{
		FMiningSiteLevelDefinition Level;
		const bool bHasCost =
			SiteComponent != nullptr && SiteComponent->GetCurrentLevelDefinition(Level) && !Level.WorkerRecruitmentCost.IsEmpty();
		RecruitWorkerButtonText->SetText(bHasCost
				? FText::FormatNamed(Settings->RecruitButtonText,
					  TEXT("Cost"),
					  MiningSiteMenuWidgetHelpers::BuildCostLines(*SiteActor, InteractingPawn, Level.WorkerRecruitmentCost, TEXT(", ")))
				: Settings->RecruitButtonNoCostText);
	}

	if (UpgradeButton != nullptr)
	{
		const bool bCanUpgrade = IsValid(SiteActor) && SiteActor->CanUpgradeFromInteraction(InteractingPawn);
		UpgradeButton->SetIsEnabled(bCanUpgrade);
	}

	const ESlateVisibility DebugVisibility =
		MiningSiteMenuWidgetHelpers::CVarShowDebugButtons.GetValueOnGameThread() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;

	if (SyncProductionButton != nullptr)
	{
		SyncProductionButton->SetVisibility(DebugVisibility);
		SyncProductionButton->SetIsEnabled(SiteActor != nullptr);
	}

	if (RecruitWorkerButton != nullptr)
	{
		RecruitWorkerButton->SetVisibility(
			SiteComponent != nullptr && SiteComponent->GetWorkerVacancies() > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		RecruitWorkerButton->SetIsEnabled(IsValid(SiteActor) && IsValid(InteractingPawn)
			&& InteractingPawn->FindComponentByClass<UACFInteractionComponent>() != nullptr && SiteActor->CanRecruitFromInteraction(InteractingPawn));
	}

	if (AdvanceDayButton != nullptr)
	{
		AdvanceDayButton->SetVisibility(DebugVisibility);
		AdvanceDayButton->SetIsEnabled(SiteActor != nullptr);
	}
}

void UMiningSiteMenuWidget::RefreshCreature()
{
	const UMiningSiteComponent* const Site = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	if (Site == nullptr || CreatureText == nullptr)
	{
		return;
	}

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	FMiningSiteLevelDefinition Level;
	const bool bProduces = Site->GetCurrentLevelDefinition(Level) && Level.AutomatedMineralsPerDay > 0;
	const bool bInReach = SiteActor->IsPlayerInReach(InteractingPawn);
	const auto FormatBonus = [](const float Bonus) { return FText::AsPercent(Bonus); };

	if (Site->HasAssignedCreature())
	{
		CreatureText->SetText(FText::FormatNamed(Settings->CreatureWorksText,
			TEXT("Creature"),
			Site->GetAssignedCreatureName(),
			TEXT("Bonus"),
			FormatBonus(Site->GetAssignedCreatureBonus())));
		CreatureButtonText->SetText(FText::FormatNamed(Settings->ReleaseCreatureText, TEXT("Creature"), Site->GetAssignedCreatureName()));
		CreatureButton->SetVisibility(ESlateVisibility::Visible);
		CreatureButton->SetIsEnabled(bInReach);
		NextCreatureButton->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	const TArray<APDDinosaurBase*> Creatures = bProduces ? Site->GetAssignableCreatures() : TArray<APDDinosaurBase*>();
	if (!Creatures.Contains(OfferedCreature.Get()))
	{
		OfferedCreature = Creatures.IsEmpty() ? nullptr : Creatures[0];
	}

	CreatureButton->SetVisibility(OfferedCreature.IsValid() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	CreatureButton->SetIsEnabled(bInReach);
	NextCreatureButton->SetVisibility(Creatures.Num() > 1 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (const APDDinosaurBase* const Creature = OfferedCreature.Get())
	{
		CreatureText->SetText(Settings->CreatureFreeText);
		CreatureButtonText->SetText(FText::FormatNamed(Settings->AssignCreatureText,
			TEXT("Creature"),
			Creature->GetCharacterName(),
			TEXT("Level"),
			FText::AsNumber(Creature->GetLevelingComponent()->GetCurrentLevel()),
			TEXT("Bonus"),
			FormatBonus(Site->GetCreatureBonus(Creature))));
		return;
	}

	CreatureText->SetText(bProduces ? Settings->NoCreatureText : Settings->CreatureNeedsMinersText);
}

FText UMiningSiteMenuWidget::BuildStatusText() const
{
	const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	if (SiteComponent == nullptr)
	{
		return NSLOCTEXT("PangeaMining", "NoMineData", "No mining site data.");
	}

	FMiningSiteLevelDefinition CurrentLevel;
	const bool bHasLevel = SiteComponent->GetCurrentLevelDefinition(CurrentLevel);
	const int32 AutoPerDay = bHasLevel ? CurrentLevel.AutomatedMineralsPerDay : 0;
	const int32 WorkerCount = SiteComponent->GetLivingWorkerCount();
	const int32 GuardCount = bHasLevel ? CurrentLevel.GuardCount : 0;
	const int32 CourierCount = bHasLevel && CurrentLevel.bShipmentUnlocked && !CurrentLevel.CourierClass.IsNull() ? 1 : 0;
	const int32 ShipmentLossPercent = bHasLevel ? FMath::RoundToInt(CurrentLevel.ShipmentLossChance * 100.0f) : 0;
	const int32 WorkerDeathPercent = bHasLevel ? FMath::RoundToInt(CurrentLevel.WorkerDeathChance * 100.0f) : 0;

	return FText::FormatNamed(GetDefault<UPangeaMiningSettings>()->MineStatusText,
		TEXT("Stored"),
		FText::AsNumber(SiteComponent->GetStoredUnits()),
		TEXT("Capacity"),
		FText::AsNumber(SiteComponent->GetStorageCapacity()),
		TEXT("Speed"),
		FText::AsNumber(SiteComponent->GetManualMiningSpeedMultiplier()),
		TEXT("Production"),
		FText::AsNumber(AutoPerDay),
		TEXT("Workers"),
		FText::AsNumber(WorkerCount),
		TEXT("Guards"),
		FText::AsNumber(GuardCount),
		TEXT("Couriers"),
		FText::AsNumber(CourierCount),
		TEXT("ShipmentLoss"),
		FText::AsNumber(ShipmentLossPercent),
		TEXT("DeathChance"),
		FText::AsNumber(WorkerDeathPercent),
		TEXT("Vacancies"),
		FText::AsNumber(SiteComponent->GetWorkerVacancies()),
		TEXT("Days"),
		FText::AsNumber(SiteComponent->GetCompletedMiningDays()));
}

FText UMiningSiteMenuWidget::BuildCostText() const
{
	const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	if (SiteComponent == nullptr)
	{
		return FText::GetEmpty();
	}

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	TArray<FMiningItemQuantity> UpgradeCost;
	SiteComponent->GetNextUpgradeCost(UpgradeCost);

	if (UpgradeCost.IsEmpty())
	{
		return Settings->NoUpgradeText;
	}

	const FText& Pattern = SiteActor->SettlementResourceActor != nullptr ? Settings->UpgradeCostStockpileText : Settings->UpgradeCostText;

	return FText::FormatNamed(
		Pattern, TEXT("Cost"), MiningSiteMenuWidgetHelpers::BuildCostLines(*SiteActor, InteractingPawn, UpgradeCost, TEXT("\n")));
}

FText UMiningSiteMenuWidget::BuildHintText() const
{
	const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	if (!IsValid(SiteActor) || SiteComponent == nullptr)
	{
		return NSLOCTEXT("PangeaMining", "NoMine", "No site selected.");
	}

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	FMiningSiteLevelDefinition NextLevel;

	if (SiteComponent->GetNextLevelDefinition(NextLevel))
	{
		return FText::FormatNamed(Settings->NextLevelText,
			TEXT("Level"),
			FText::AsNumber(NextLevel.Level),
			TEXT("Capacity"),
			FText::AsNumber(NextLevel.StorageCapacity),
			TEXT("Production"),
			FText::AsNumber(NextLevel.AutomatedMineralsPerDay));
	}

	return Settings->LastLevelText;
}

void UMiningSiteMenuWidget::UpdateActionLabels()
{
	if (UpgradeButtonText != nullptr)
	{
		const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
		const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
		FMiningSiteLevelDefinition NextLevel;

		if (SiteComponent != nullptr && SiteComponent->GetNextLevelDefinition(NextLevel))
		{
			UpgradeButtonText->SetText(FText::FormatNamed(Settings->UpgradeButtonText, TEXT("Level"), FText::AsNumber(NextLevel.Level)));
		}
		else
		{
			UpgradeButtonText->SetText(Settings->UpgradeButtonLastLevelText);
		}
	}

	if (SyncProductionButtonText != nullptr)
	{
		SyncProductionButtonText->SetText(FText::FromString(TEXT("Sync Elapsed Production")));
	}

	if (AdvanceDayButtonText != nullptr)
	{
		AdvanceDayButtonText->SetText(FText::FromString(TEXT("Advance One Simulated Day")));
	}
}

void UMiningSiteMenuWidget::HandleRefreshTick()
{
	RefreshUI();
}

void UMiningSiteMenuWidget::CloseMenu()
{
	if (IsValid(SiteActor))
	{
		SiteActor->ClearActiveMenuWidget(this);
	}

	FMiningUIPresentation::Close(this);
}

void UMiningSiteMenuWidget::OnUpgradeClicked()
{
	if (IsValid(SiteActor))
	{
		SiteActor->ServerPurchaseNextUpgrade(InteractingPawn);
	}

	RefreshUI();
}

void UMiningSiteMenuWidget::SendInteraction(const FString& InteractionType)
{
	if (!IsValid(SiteActor) || !IsValid(InteractingPawn))
	{
		return;
	}

	if (UACFInteractionComponent* Interaction = InteractingPawn->FindComponentByClass<UACFInteractionComponent>())
	{
		Interaction->SetCurrentBestInteractable(SiteActor);
		Interaction->Interact(InteractionType); // Owned-pawn RPC; the server validates the request and the range.
	}

	RefreshUI();
}

void UMiningSiteMenuWidget::OnRecruitWorkerClicked()
{
	SendInteraction(TEXT("Mining.RecruitWorker"));
}

void UMiningSiteMenuWidget::OnCreatureClicked()
{
	if (IsValid(SiteActor) && SiteActor->MiningSiteComponent != nullptr && SiteActor->MiningSiteComponent->HasAssignedCreature())
	{
		SendInteraction(TEXT("Mining.ReleaseCreature"));
	}
	else if (OfferedCreature.IsValid())
	{
		SendInteraction(TEXT("Mining.AssignCreature:") + IPDCreatureIdentityInterface::Execute_GetCreatureId(OfferedCreature.Get()).ToString());
	}
}

void UMiningSiteMenuWidget::OnNextCreatureClicked()
{
	if (!IsValid(SiteActor) || SiteActor->MiningSiteComponent == nullptr)
	{
		return;
	}

	const TArray<APDDinosaurBase*> Creatures = SiteActor->MiningSiteComponent->GetAssignableCreatures();
	if (!Creatures.IsEmpty())
	{
		OfferedCreature = Creatures[(Creatures.IndexOfByKey(OfferedCreature.Get()) + 1) % Creatures.Num()];
	}

	RefreshUI();
}

void UMiningSiteMenuWidget::OnSyncProductionClicked()
{
	if (IsValid(SiteActor))
	{
		SiteActor->ServerSyncProduction();
	}

	RefreshUI();
}

void UMiningSiteMenuWidget::OnAdvanceDayClicked()
{
	if (IsValid(SiteActor))
	{
		SiteActor->ServerAdvanceOneSimulatedDay();
	}

	RefreshUI();
}

void UMiningSiteMenuWidget::OnCloseClicked()
{
	CloseMenu();
}
