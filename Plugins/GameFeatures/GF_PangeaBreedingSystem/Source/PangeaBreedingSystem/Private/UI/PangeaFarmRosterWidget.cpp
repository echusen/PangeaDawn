// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "UI/PangeaFarmRosterWidget.h"

#include "ARSLevelingComponent.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/PangeaBreedableComponent.h"
#include "Components/PangeaBreedingFarmComponent.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Components/TextBlock.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "UI/PangeaBreedingFarmWidget.h"

void UPangeaFarmRosterEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	MoveButton->OnClicked.AddUniqueDynamic(this, &UPangeaFarmRosterEntryWidget::Move);
}

void UPangeaFarmRosterEntryWidget::Show(APDDinosaurBase* NewCreature, UPangeaBreedingFarmComponent* NewFarm)
{
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	if (NewCreature == nullptr || NewFarm == nullptr || Commander == nullptr)
	{
		return;
	}

	const bool bNewCreature = Creature != NewCreature;
	Creature = NewCreature;
	Farm = NewFarm;

	NameText->SetText(FText::Format(NSLOCTEXT("PangeaCompanions", "NameAndLevel", "{0}  Lv {1}"),
		NewCreature->GetCharacterName(),
		FText::AsNumber(NewCreature->GetLevelingComponent()->GetCurrentLevel())));

	FText Reason;
	const bool bCanMove = NewCreature->IsAtFarm() ? Commander->CanTakeAlong(NewCreature, Reason) : NewFarm->CanSendToFarm(NewCreature, Reason);
	const UPangeaBreedableComponent* const Breedable = NewCreature->FindComponentByClass<UPangeaBreedableComponent>();
	const ECreatureGender Gender = Breedable != nullptr ? Breedable->GetGender() : ECreatureGender::Unspecified;
	const FText Sex = Gender == ECreatureGender::Male ? NSLOCTEXT("PangeaUI", "Male", "Male, ")
		: Gender == ECreatureGender::Female			  ? NSLOCTEXT("PangeaUI", "Female", "Female, ")
													  : FText::GetEmpty();
	DetailText->SetText(FText::Format(NSLOCTEXT("PangeaUI", "RosterDetail", "{0}affection {1}. {2}"),
		Sex,
		FText::AsNumber(FMath::RoundToInt32(NewCreature->GetAffection())),
		bCanMove ? Commander->GetActivityText(NewCreature) : Reason));

	MoveLabel->SetText(NewCreature->IsAtFarm() ? NSLOCTEXT("PangeaUI", "TakeAlong", "Take along") : NSLOCTEXT("PangeaUI", "SendToFarm", "Send to farm"));
	MoveButton->SetIsEnabled(bCanMove);

	if (bNewCreature && Portrait != nullptr)
	{
		const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(NewCreature);
		UTexture2D* const Picture = Definition != nullptr ? Definition->CharacterPortrait : nullptr;
		Portrait->SetVisibility(Picture != nullptr ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		if (Picture != nullptr)
		{
			Portrait->SetBrushFromTexture(Picture);
		}
	}
}

void UPangeaFarmRosterEntryWidget::Move()
{
	UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	if (!Creature.IsValid() || !Farm.IsValid() || Commander == nullptr)
	{
		return;
	}

	FText Reason;
	const bool bMoved = Creature->IsAtFarm() ? Commander->TakeAlong(Creature.Get(), Reason) : Farm->SendToFarm(Creature.Get(), Reason);
	if (!bMoved)
	{
		UPangeaProgressionLibrary::ShowNotification(GetOwningPlayer(), Reason);
	}
}

void UPangeaFarmRosterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UpgradeButton->OnClicked.AddUniqueDynamic(this, &UPangeaFarmRosterWidget::Upgrade);
}

void UPangeaFarmRosterWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	SecondsToRefresh -= InDeltaTime;
	if (SecondsToRefresh <= 0.0f)
	{
		const float RefreshSeconds = 0.1f;
		SecondsToRefresh = RefreshSeconds;
		Refresh();
	}
}

void UPangeaFarmRosterWidget::Refresh()
{
	const UPangeaBreedingFarmWidget* const Page = GetTypedOuter<UPangeaBreedingFarmWidget>();
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	if (Page == nullptr || !IsValid(Page->CurrentFarm) || Commander == nullptr)
	{
		return;
	}

	const TArray<APDDinosaurBase*> Companions = Commander->GetHerd(false);
	const TArray<APDDinosaurBase*> Residents = Commander->GetHerd(true);
	FillList(*CompanionList, Companions, Page->CurrentFarm);
	FillList(*FarmList, Residents, Page->CurrentFarm);

	const FPangeaFarmLevel Rules = Commander->GetFarmLevelRules();
	CompanionCount->SetText(FText::Format(
		NSLOCTEXT("PangeaUI", "WithYou", "With you  {0}/{1}"), FText::AsNumber(Companions.Num()), FText::AsNumber(Rules.CompanionSlots)));

	const int32 Used = Page->CurrentFarm->GetUsedSlots();
	const int32 Young = Used - Residents.Num();
	FarmCount->SetText(FText::Format(Young > 0 ? NSLOCTEXT("PangeaUI", "AtFarmYoung", "At the farm  {0}/{1}   ({2} young or in the egg)")
											: NSLOCTEXT("PangeaUI", "AtFarm", "At the farm  {0}/{1}"),
		FText::AsNumber(Used),
		FText::AsNumber(Rules.FarmSlots),
		FText::AsNumber(Young)));

	LevelText->SetText(FText::Format(NSLOCTEXT("PangeaUI", "FarmLevel", "Farm level {0}"), FText::AsNumber(Commander->GetFarmLevel())));
	UpgradeText->SetText(Commander->GetFarmUpgradeText());
	UpgradeButton->SetIsEnabled(Commander->CanUpgradeFarm());
}

void UPangeaFarmRosterWidget::FillList(UPanelWidget& List, const TArray<APDDinosaurBase*>& Creatures, UPangeaBreedingFarmComponent* Farm)
{
	// Rows stay and change their creature, so that a click or the gamepad focus survives a refresh.
	while (List.GetChildrenCount() > Creatures.Num())
	{
		List.RemoveChildAt(List.GetChildrenCount() - 1);
	}

	while (EntryClass && List.GetChildrenCount() < Creatures.Num())
	{
		List.AddChild(CreateWidget<UPangeaFarmRosterEntryWidget>(this, EntryClass));
	}

	for (int32 Index = 0; Index < List.GetChildrenCount(); ++Index)
	{
		if (UPangeaFarmRosterEntryWidget* const Entry = Cast<UPangeaFarmRosterEntryWidget>(List.GetChildAt(Index)))
		{
			Entry->Show(Creatures[Index], Farm);
		}
	}
}

void UPangeaFarmRosterWidget::Upgrade()
{
	if (UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this))
	{
		Commander->UpgradeFarm();
	}
}
