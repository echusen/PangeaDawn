#include "UI/PangeaCompanionListWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"

#include "ACFGASStatisticsComponent.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"

void UPangeaCompanionListWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	List = WidgetTree->ConstructWidget<UVerticalBox>();
	WidgetTree->RootWidget = List;
	Hint = MakeText(11, FLinearColor(1.0f, 1.0f, 1.0f, 0.6f));
	Hint->SetText(HintText);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetRenderOpacity(0.0f);
}

UTextBlock* UPangeaCompanionListWidget::MakeText(const int32 Size, const FLinearColor& Color)
{
	UTextBlock* const Text = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = Size;
	Text->SetFont(Font);
	Text->SetColorAndOpacity(Color);
	Text->SetShadowOffset(FVector2D(1.0, 1.0));
	return Text;
}

void UPangeaCompanionListWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	SecondsToRefresh -= InDeltaTime;
	if (SecondsToRefresh <= 0.0f)
	{
		const float RefreshSeconds = 0.2f;
		SecondsToRefresh = RefreshSeconds;
		Refresh();
	}
}

void UPangeaCompanionListWidget::Refresh()
{
	const APlayerController* const Player = GetOwningPlayer();
	const UPangeaCompanionCommandComponent* const Commander =
		Player != nullptr ? Player->FindComponentByClass<UPangeaCompanionCommandComponent>() : nullptr;
	TArray<APDDinosaurBase*> Creatures;
	if (Commander != nullptr)
	{
		Creatures = Commander->GetCompanions();
		Creatures.Append(Commander->GetPackedCompanions());
	}

	// Opacity instead of visibility: a hidden widget stops ticking and could never show itself again.
	SetRenderOpacity(Creatures.IsEmpty() ? 0.0f : 1.0f);

	const int32 RowCount = FMath::Min(Creatures.Num(), MaxRows);
	while (Rows.Num() < RowCount)
	{
		AddRow();
	}

	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		if (UBorder* const Border = Rows[Index].Border.Get())
		{
			Border->SetVisibility(Index < RowCount ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}

		if (Index < RowCount)
		{
			UpdateRow(Rows[Index], *Creatures[Index], *Commander);
		}
	}
}

void UPangeaCompanionListWidget::AddRow()
{
	FRow& Row = Rows.AddDefaulted_GetRef();
	UTextBlock* const Name = MakeText(13, FLinearColor::White);
	UTextBlock* const Activity = MakeText(11, FLinearColor(0.75f, 0.75f, 0.75f));

	UHorizontalBox* const Line = WidgetTree->ConstructWidget<UHorizontalBox>();
	Line->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UHorizontalBoxSlot* const ActivitySlot = Line->AddChildToHorizontalBox(Activity);
	ActivitySlot->SetVerticalAlignment(VAlign_Center);
	ActivitySlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));

	UProgressBar* const Health = WidgetTree->ConstructWidget<UProgressBar>();
	USizeBox* const HealthSize = WidgetTree->ConstructWidget<USizeBox>();
	HealthSize->SetHeightOverride(5.0f);
	HealthSize->SetContent(Health);

	UVerticalBox* const Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Content->AddChildToVerticalBox(Line);
	Content->AddChildToVerticalBox(HealthSize)->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

	UBorder* const Border = WidgetTree->ConstructWidget<UBorder>();
	Border->SetPadding(FMargin(10.0f, 6.0f));
	Border->SetContent(Content);

	// The hint stays last.
	Hint->RemoveFromParent();
	List->AddChildToVerticalBox(Border)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 5.0f));
	List->AddChildToVerticalBox(Hint);

	Row.Border = Border;
	Row.Name = Name;
	Row.Activity = Activity;
	Row.Health = Health;
}

void UPangeaCompanionListWidget::UpdateRow(
	const FRow& Row, const APDDinosaurBase& Creature, const UPangeaCompanionCommandComponent& Commander) const
{
	const UACFGASStatisticsComponent* const Statistics = Creature.GetStatisticsComponent();
	const FGameplayTag HealthTag = FGameplayTag::RequestGameplayTag(TEXT("RPG.Statistics.Health"));
	const float MaxHealth = Statistics->GetMaxValueForStatitstic(HealthTag);
	const float HealthShare = MaxHealth > 0.0f ? Statistics->GetCurrentValueForStatitstic(HealthTag) / MaxHealth : 0.0f;

	Row.Name->SetText(FText::Format(NSLOCTEXT("PangeaCompanions", "NameAndLevel", "{0}  Lv {1}"),
		Creature.GetCharacterName(),
		FText::AsNumber(Creature.GetLevelingComponent()->GetCurrentLevel())));

	const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(&Creature);
	const bool bHelps = Definition != nullptr && !Definition->CompanionEffectText.IsEmpty() && Commander.IsHelping(&Creature);
	Row.Activity->SetText(bHelps ? FText::Format(NSLOCTEXT("PangeaCompanions", "ActivityAndBonus", "{0}, {1}"),
									   Commander.GetActivityText(&Creature),
									   Definition->CompanionEffectText)
								 : Commander.GetActivityText(&Creature));

	const float LowHealth = 0.3f;
	Row.Health->SetPercent(HealthShare);
	Row.Health->SetFillColorAndOpacity(HealthShare < LowHealth ? FLinearColor(0.85f, 0.12f, 0.08f) : FLinearColor(0.3f, 0.7f, 0.25f));

	// The outline marks who gets the next order.
	const bool bChosen = Commander.GetRecipient() == &Creature;
	const float CornerRadius = 5.0f;
	Row.Border->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.015f, 0.018f, 0.022f, 0.7f),
		CornerRadius,
		bChosen ? FLinearColor(0.85f, 0.58f, 0.2f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f),
		1.5f));
}
