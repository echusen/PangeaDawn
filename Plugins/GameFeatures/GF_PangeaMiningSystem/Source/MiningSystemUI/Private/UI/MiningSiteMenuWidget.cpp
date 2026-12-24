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
#include "UI/MiningUIPresentation.h"

namespace MiningSiteMenuWidgetHelpers
{
TAutoConsoleVariable<bool> CVarShowDebugButtons(
	TEXT("Pangea.Mining.ShowDebugButtons"), false, TEXT("Shows the sync and advance-day buttons in the mining site menu."));

/** Formats each cost line as "Name have/need", counted in the inventory that pays for it. */
FString BuildCostLines(const AMiningSiteActor& Site, const APawn* InteractingPawn, const TArray<FMiningItemQuantity>& Cost, const TCHAR* Separator)
{
	const AActor* const Payer = Site.SettlementResourceActor != nullptr ? Site.SettlementResourceActor.Get() : static_cast<const AActor*>(InteractingPawn);
	const UACFInventoryComponent* const Inventory = Payer != nullptr ? Payer->FindComponentByClass<UACFInventoryComponent>() : nullptr;
	TArray<FString> Lines;
	Lines.Reserve(Cost.Num());

	for (const FMiningItemQuantity& Entry : Cost)
	{
		UClass* const ItemClass = Entry.ItemClass.Get();
		const UACFItem* const Item = ItemClass != nullptr ? Cast<UACFItem>(ItemClass->GetDefaultObject()) : nullptr;
		const FString ItemName = Item != nullptr ? Item->GetItemName().ToString() : GetNameSafe(ItemClass);
		const int32 Available = Inventory != nullptr && Item != nullptr ? Inventory->GetTotalCountOfItemsByClass(ItemClass) : 0;
		Lines.Add(FString::Printf(TEXT("%s %d/%d"), *ItemName, Available, Entry.Quantity));
	}

	return FString::Join(Lines, Separator);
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
		OutText = FMiningUIPresentation::Text(WidgetTree, TextName);
		OutText->SetText(Label);
		OutText->SetJustification(ETextJustify::Center);
		OutText->SetAutoWrapText(false); // A label that changes would wrap at the width of the old one.
		OutButton->AddChild(OutText);
		if (UVerticalBoxSlot* Slot = RootBox->AddChildToVerticalBox(OutButton))
		{
			Slot->SetPadding(FMargin(8.0f, 4.0f));
		}
	};

	TitleText = AddText(TEXT("TitleText"), 28);
	HintText = AddText(TEXT("HintText"), 16);
	StatusText = AddText(TEXT("StatusText"), 18);
	CostText = AddText(TEXT("CostText"), 18);

	AddButton(TEXT("UpgradeButton"), TEXT("UpgradeButtonText"), FText::FromString(TEXT("Upgrade")), UpgradeButton, UpgradeButtonText);
	AddButton(TEXT("RecruitWorkerButton"),
		TEXT("RecruitWorkerButtonText"),
		FText::FromString(TEXT("Recruit One Miner")),
		RecruitWorkerButton,
		RecruitWorkerButtonText);
	RecruitWorkerButton->OnClicked.AddDynamic(this, &ThisClass::OnRecruitWorkerClicked);
	CreatureText = AddText(TEXT("CreatureText"), 18);
	AddButton(TEXT("CreatureButton"), TEXT("CreatureButtonText"), FText::GetEmpty(), CreatureButton, CreatureButtonText);
	CreatureButton->OnClicked.AddDynamic(this, &ThisClass::OnCreatureClicked);
	AddButton(TEXT("NextCreatureButton"),
		TEXT("NextCreatureButtonText"),
		NSLOCTEXT("PangeaMining", "NextCreature", "Choose Another Creature"),
		NextCreatureButton,
		NextCreatureButtonText);
	NextCreatureButton->OnClicked.AddDynamic(this, &ThisClass::OnNextCreatureClicked);
	AddButton(TEXT("SyncProductionButton"),
		TEXT("SyncProductionButtonText"),
		FText::FromString(TEXT("Sync Production")),
		SyncProductionButton,
		SyncProductionButtonText);
	AddButton(TEXT("AdvanceDayButton"), TEXT("AdvanceDayButtonText"), FText::FromString(TEXT("Advance Day")), AdvanceDayButton, AdvanceDayButtonText);
	AddButton(TEXT("CloseButton"), TEXT("CloseButtonText"), FText::FromString(TEXT("Close")), CloseButton, CloseButtonText);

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

	TitleText->SetText(FText::Format(FText::FromString(TEXT("Mining Site Level {0}")), FText::AsNumber(FMath::Max(0, CurrentLevel))));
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
		RecruitWorkerButtonText->SetText(FText::FromString(bHasCost
				? FString::Printf(TEXT("Recruit One Miner: %s"),
					  *MiningSiteMenuWidgetHelpers::BuildCostLines(*SiteActor, InteractingPawn, Level.WorkerRecruitmentCost, TEXT(", ")))
				: TEXT("Recruitment cost not configured")));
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

	FMiningSiteLevelDefinition Level;
	const bool bProduces = Site->GetCurrentLevelDefinition(Level) && Level.AutomatedMineralsPerDay > 0;
	const bool bInReach = SiteActor->IsPlayerInReach(InteractingPawn);
	const auto FormatBonus = [](const float Bonus) { return FText::AsPercent(Bonus); };

	if (Site->HasAssignedCreature())
	{
		CreatureText->SetText(FText::Format(NSLOCTEXT("PangeaMining", "CreatureWorks", "{0} works here: +{1} ore. It cannot follow or fight meanwhile."),
			Site->GetAssignedCreatureName(),
			FormatBonus(Site->GetAssignedCreatureBonus())));
		CreatureButtonText->SetText(FText::Format(NSLOCTEXT("PangeaMining", "ReleaseCreature", "Call {0} Back"), Site->GetAssignedCreatureName()));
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
		CreatureText->SetText(NSLOCTEXT("PangeaMining", "CreatureFree", "A tamed creature can haul ore here. It cannot follow or fight while it works."));
		CreatureButtonText->SetText(FText::Format(NSLOCTEXT("PangeaMining", "AssignCreature", "Put {0} (Level {1}) To Work: +{2} Ore"),
			Creature->GetCharacterName(),
			FText::AsNumber(Creature->GetLevelingComponent()->GetCurrentLevel()),
			FormatBonus(Site->GetCreatureBonus(Creature))));
		return;
	}

	CreatureText->SetText(bProduces ? NSLOCTEXT("PangeaMining", "NoCreature", "Bring a tamed creature here to haul ore and raise production.")
									: NSLOCTEXT("PangeaMining", "CreatureNeedsMiners", "Once miners work here, a tamed creature can help them."));
}

FText UMiningSiteMenuWidget::BuildStatusText() const
{
	const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	if (SiteComponent == nullptr)
	{
		return FText::FromString(TEXT("No mining site data."));
	}

	FMiningSiteLevelDefinition CurrentLevel;
	const bool bHasLevel = SiteComponent->GetCurrentLevelDefinition(CurrentLevel);
	const int32 AutoPerDay = bHasLevel ? CurrentLevel.AutomatedMineralsPerDay : 0;
	const int32 WorkerCount = SiteComponent->GetLivingWorkerCount();
	const int32 GuardCount = bHasLevel ? CurrentLevel.GuardCount : 0;
	const int32 CourierCount = bHasLevel && CurrentLevel.bShipmentUnlocked && !CurrentLevel.CourierClass.IsNull() ? 1 : 0;
	const int32 ShipmentLossPercent = bHasLevel ? FMath::RoundToInt(CurrentLevel.ShipmentLossChance * 100.0f) : 0;
	const int32 WorkerDeathPercent = bHasLevel ? FMath::RoundToInt(CurrentLevel.WorkerDeathChance * 100.0f) : 0;

	return FText::Format(
		FText::FromString(TEXT(
			"Stored: {0}/{1}\nManual Speed: {2}x\nFull-Crew Production: {3}/day (scales with living miners)\nLiving Workers: {4}  Guards: {5}  Couriers: {6}\nShipment Loss: {7}%  Day-End Death Chance: {8}% per living miner, unattended only\nVacancies: {9}  Completed Mining Days: {10}")),
		FText::AsNumber(SiteComponent->GetStoredUnits()),
		FText::AsNumber(SiteComponent->GetStorageCapacity()),
		FText::AsNumber(SiteComponent->GetManualMiningSpeedMultiplier()),
		FText::AsNumber(AutoPerDay),
		FText::AsNumber(WorkerCount),
		FText::AsNumber(GuardCount),
		FText::AsNumber(CourierCount),
		FText::AsNumber(ShipmentLossPercent),
		FText::AsNumber(WorkerDeathPercent),
		FText::AsNumber(SiteComponent->GetWorkerVacancies()),
		FText::AsNumber(SiteComponent->GetCompletedMiningDays()));
}

FText UMiningSiteMenuWidget::BuildCostText() const
{
	const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	if (SiteComponent == nullptr)
	{
		return FText::GetEmpty();
	}

	TArray<FMiningItemQuantity> UpgradeCost;
	SiteComponent->GetNextUpgradeCost(UpgradeCost);

	if (UpgradeCost.IsEmpty())
	{
		return FText::FromString(TEXT("No further upgrades."));
	}

	const TCHAR* const Heading = SiteActor->SettlementResourceActor != nullptr ? TEXT("Next Upgrade Cost, paid from the settlement stockpile:")
																			: TEXT("Next Upgrade Cost:");
	return FText::FromString(
		FString::Printf(TEXT("%s\n%s"), Heading, *MiningSiteMenuWidgetHelpers::BuildCostLines(*SiteActor, InteractingPawn, UpgradeCost, TEXT("\n"))));
}

FText UMiningSiteMenuWidget::BuildHintText() const
{
	const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
	if (!IsValid(SiteActor) || SiteComponent == nullptr)
	{
		return FText::FromString(TEXT("No site selected."));
	}

	FMiningSiteLevelDefinition NextLevel;

	if (SiteComponent->GetNextLevelDefinition(NextLevel))
	{
		return FText::Format(FText::FromString(TEXT("Next Level: {0}  Storage: {1}  Auto/Day: {2}")),
			FText::AsNumber(NextLevel.Level),
			FText::AsNumber(NextLevel.StorageCapacity),
			FText::AsNumber(NextLevel.AutomatedMineralsPerDay));
	}

	return FText::FromString(TEXT("Site is at max level."));
}

void UMiningSiteMenuWidget::UpdateActionLabels()
{
	if (UpgradeButtonText != nullptr)
	{
		const UMiningSiteComponent* SiteComponent = IsValid(SiteActor) ? SiteActor->MiningSiteComponent : nullptr;
		FMiningSiteLevelDefinition NextLevel;

		if (SiteComponent != nullptr && SiteComponent->GetNextLevelDefinition(NextLevel))
		{
			UpgradeButtonText->SetText(FText::Format(FText::FromString(TEXT("Upgrade To Level {0}")), FText::AsNumber(NextLevel.Level)));
		}
		else
		{
			UpgradeButtonText->SetText(FText::FromString(TEXT("Max Level Reached")));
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
