#include "UI/PangeaCreatureLogWidget.h"

#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"

#include "Components/PangeaCreatureLogComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaCreatureLogFragment.h"
#include "Skill/PangeaTrackingLibrary.h"

void UPangeaCreatureLogEntryWidget::InitFromDefinition(const UPangeaCreatureDefinition& Definition, const bool bIdentified)
{
	const UPangeaCreatureLogFragment* const Text = Definition.GetFragment<UPangeaCreatureLogFragment>();
	NameText->SetText(bIdentified ? Definition.ChatacterName : NSLOCTEXT("PangeaCreatureLog", "Unknown", "Unknown creature"));
	DescriptionText->SetText(bIdentified && Text != nullptr
			? Text->Description
			: NSLOCTEXT("PangeaCreatureLog", "HowToIdentify", "Crouch and watch it with your hunter senses until the ring is full to identify it."));
	FactsText->SetText(Text != nullptr ? Text->Facts : FText::GetEmpty());
	FactsText->SetVisibility(bIdentified ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UPangeaCreatureLogWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshEntries();
}

void UPangeaCreatureLogWidget::RefreshEntries()
{
	const APawn* const Pawn = GetOwningPlayerPawn();
	const UPangeaCreatureLogComponent* const Log = Pawn != nullptr ? Pawn->FindComponentByClass<UPangeaCreatureLogComponent>() : nullptr;
	EntryList->ClearChildren();
	if (Log == nullptr || EntryClass == nullptr)
	{
		return;
	}

	int32 IdentifiedCount = 0;

	for (const UPangeaCreatureDefinition* const Definition : Log->GetSpecies())
	{
		if (Definition == nullptr)
		{
			continue;
		}

		const bool bIdentified = Log->IsIdentified(Definition);
		IdentifiedCount += bIdentified ? 1 : 0;
		UPangeaCreatureLogEntryWidget* const Row = CreateWidget<UPangeaCreatureLogEntryWidget>(this, EntryClass);
		Row->InitFromDefinition(*Definition, bIdentified);
		EntryList->AddChild(Row);
	}

	if (CountText != nullptr)
	{
		CountText->SetText(FText::Format(
			NSLOCTEXT("PangeaCreatureLog", "CountAndSkill", "{0} / {1}   Tracking {2}"), IdentifiedCount, Log->GetSpecies().Num(), UPangeaTrackingLibrary::GetTrackingSkillOf(GetOwningPlayerPawn())));
	}
}
