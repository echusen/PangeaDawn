// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "UI/PangeaStableRosterWidget.h"

#include "ARSLevelingComponent.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/PangeaBreedableComponent.h"
#include "Components/PangeaBreedingStableComponent.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Components/TextBlock.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "UI/PangeaBreedingStableWidget.h"

void UPangeaStableRosterEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	MoveButton->OnClicked.AddUniqueDynamic(this, &UPangeaStableRosterEntryWidget::Move);
}

void UPangeaStableRosterEntryWidget::Show(APDDinosaurBase* NewCreature, UPangeaBreedingStableComponent* NewStable)
{
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	if (NewCreature == nullptr || NewStable == nullptr || Commander == nullptr)
	{
		return;
	}

	const bool bNewCreature = Creature != NewCreature;
	Creature = NewCreature;
	Stable = NewStable;

	NameText->SetText(FText::Format(NSLOCTEXT("PangeaCompanions", "NameAndLevel", "{0}  Lv {1}"),
		NewCreature->GetCharacterName(),
		FText::AsNumber(NewCreature->GetLevelingComponent()->GetCurrentLevel())));

	FText Reason;
	const bool bCanMove = NewCreature->IsAtStable() ? Commander->CanTakeAlong(NewCreature, Reason) : NewStable->CanSendToStable(NewCreature, Reason);
	const UPangeaBreedableComponent* const Breedable = NewCreature->FindComponentByClass<UPangeaBreedableComponent>();
	const ECreatureGender Gender = Breedable != nullptr ? Breedable->GetGender() : ECreatureGender::Unspecified;
	const FText Sex = Gender == ECreatureGender::Male ? NSLOCTEXT("PangeaUI", "Male", "Male, ")
		: Gender == ECreatureGender::Female			  ? NSLOCTEXT("PangeaUI", "Female", "Female, ")
													  : FText::GetEmpty();
	DetailText->SetText(FText::Format(NSLOCTEXT("PangeaUI", "RosterDetail", "{0}affection {1}. {2}"),
		Sex,
		FText::AsNumber(FMath::RoundToInt32(NewCreature->GetAffection())),
		bCanMove ? Commander->GetActivityText(NewCreature) : Reason));

	MoveLabel->SetText(NewCreature->IsAtStable() ? NSLOCTEXT("PangeaUI", "TakeAlong", "Take along") : NSLOCTEXT("PangeaUI", "SendToStable", "Send to stable"));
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

void UPangeaStableRosterEntryWidget::Move()
{
	UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	if (!Creature.IsValid() || !Stable.IsValid() || Commander == nullptr)
	{
		return;
	}

	FText Reason;
	const bool bMoved = Creature->IsAtStable() ? Commander->TakeAlong(Creature.Get(), Reason) : Stable->SendToStable(Creature.Get(), Reason);
	if (!bMoved)
	{
		UPangeaProgressionLibrary::ShowNotification(GetOwningPlayer(), Reason);
	}
}

void UPangeaStableRosterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UpgradeButton->OnClicked.AddUniqueDynamic(this, &UPangeaStableRosterWidget::Upgrade);
}

void UPangeaStableRosterWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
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

void UPangeaStableRosterWidget::Refresh()
{
	const UPangeaBreedingStableWidget* const Page = GetTypedOuter<UPangeaBreedingStableWidget>();
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	if (Page == nullptr || !IsValid(Page->CurrentStable) || Commander == nullptr)
	{
		return;
	}

	const TArray<APDDinosaurBase*> Companions = Commander->GetHerd(false);
	const TArray<APDDinosaurBase*> Residents = Commander->GetHerd(true);
	FillList(*CompanionList, Companions, Page->CurrentStable);
	FillList(*StableList, Residents, Page->CurrentStable);

	const FPangeaStableLevel Rules = Commander->GetStableLevelRules();
	CompanionCount->SetText(FText::Format(
		NSLOCTEXT("PangeaUI", "WithYou", "With you  {0}/{1}"), FText::AsNumber(Companions.Num()), FText::AsNumber(Rules.CompanionSlots)));

	const int32 Used = Page->CurrentStable->GetUsedSlots();
	const int32 Young = Used - Residents.Num();
	StableCount->SetText(FText::Format(Young > 0 ? NSLOCTEXT("PangeaUI", "AtStableYoung", "At the stable  {0}/{1}   ({2} young or in the egg)")
											: NSLOCTEXT("PangeaUI", "AtStable", "At the stable  {0}/{1}"),
		FText::AsNumber(Used),
		FText::AsNumber(Rules.StableSlots),
		FText::AsNumber(Young)));

	LevelText->SetText(FText::Format(NSLOCTEXT("PangeaUI", "StableLevel", "Stable level {0}"), FText::AsNumber(Commander->GetStableLevel())));
	UpgradeText->SetText(Commander->GetStableUpgradeText());
	UpgradeButton->SetIsEnabled(Commander->CanUpgradeStable());
}

void UPangeaStableRosterWidget::FillList(UPanelWidget& List, const TArray<APDDinosaurBase*>& Creatures, UPangeaBreedingStableComponent* Stable)
{
	// Rows stay and change their creature, so that a click or the gamepad focus survives a refresh.
	while (List.GetChildrenCount() > Creatures.Num())
	{
		List.RemoveChildAt(List.GetChildrenCount() - 1);
	}

	while (EntryClass && List.GetChildrenCount() < Creatures.Num())
	{
		List.AddChild(CreateWidget<UPangeaStableRosterEntryWidget>(this, EntryClass));
	}

	for (int32 Index = 0; Index < List.GetChildrenCount(); ++Index)
	{
		if (UPangeaStableRosterEntryWidget* const Entry = Cast<UPangeaStableRosterEntryWidget>(List.GetChildAt(Index)))
		{
			Entry->Show(Creatures[Index], Stable);
		}
	}
}

void UPangeaStableRosterWidget::Upgrade()
{
	if (UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this))
	{
		Commander->UpgradeStable();
	}
}
