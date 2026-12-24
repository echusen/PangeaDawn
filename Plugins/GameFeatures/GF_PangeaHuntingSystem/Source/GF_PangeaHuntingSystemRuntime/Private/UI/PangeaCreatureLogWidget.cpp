#include "UI/PangeaCreatureLogWidget.h"

#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"

#include "Components/PangeaCreatureLogComponent.h"
#include "DataAssets/PangeaCreatureLogData.h"

void UPangeaCreatureLogEntryWidget::InitFromEntry(const FPangeaCreatureLogEntry& Entry, const bool bIdentified)
{
	NameText->SetText(bIdentified ? Entry.Name : NSLOCTEXT("PangeaCreatureLog", "Unknown", "Unknown creature"));
	DescriptionText->SetText(
		bIdentified ? Entry.Description : NSLOCTEXT("PangeaCreatureLog", "HowToIdentify", "Crouch and watch it with your hunter senses until the ring is full to identify it."));
	FactsText->SetText(Entry.Facts);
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
	if (Log == nullptr || Log->GetLogData() == nullptr || EntryClass == nullptr)
	{
		return;
	}

	int32 IdentifiedCount = 0;

	for (const FPangeaCreatureLogEntry& Entry : Log->GetLogData()->Entries)
	{
		const bool bIdentified = Log->IsIdentified(Entry);
		IdentifiedCount += bIdentified ? 1 : 0;
		UPangeaCreatureLogEntryWidget* const Row = CreateWidget<UPangeaCreatureLogEntryWidget>(this, EntryClass);
		Row->InitFromEntry(Entry, bIdentified);
		EntryList->AddChild(Row);
	}

	if (CountText != nullptr)
	{
		CountText->SetText(FText::Format(NSLOCTEXT("PangeaCreatureLog", "Count", "{0} / {1}"), IdentifiedCount, Log->GetLogData()->Entries.Num()));
	}
}
