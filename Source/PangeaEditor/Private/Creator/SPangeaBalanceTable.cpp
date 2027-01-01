#include "Creator/SPangeaBalanceTable.h"

#include "Editor.h"
#include "FileHelpers.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SHyperlink.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"

#include "Creator/PangeaBalanceSheet.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Definitions/PangeaCreatureDefinition.h"

#define LOCTEXT_NAMESPACE "PangeaBalanceTable"

namespace PangeaBalanceTableHelpers
{
static const FName CreatureColumn = TEXT("Creature");

/** A value this many times above or below the middle of its column is worth a second look. */
static constexpr float OutlierFactor = 2.0f;

static constexpr float CellWidth = 76.0f;
static constexpr float NameWidth = 190.0f;
} // namespace PangeaBalanceTableHelpers

/** One creature. */
class SPangeaBalanceRow : public SMultiColumnTableRow<SPangeaBalanceTable::FCreature>
{
public:
	SLATE_BEGIN_ARGS(SPangeaBalanceRow)
	{
	}
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments,
		const TSharedRef<STableViewBase>& Owner,
		const SPangeaBalanceTable::FCreature& InCreature,
		const TSharedRef<SPangeaBalanceTable>& InTable)
	{
		Creature = InCreature;
		Table = InTable;
		SMultiColumnTableRow::Construct(FSuperRowType::FArguments(), Owner);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override
	{
		const TSharedPtr<SPangeaBalanceTable> Pinned = Table.Pin();
		return Pinned.IsValid() ? Pinned->MakeCell(Creature, ColumnName) : SNullWidget::NullWidget;
	}

private:
	SPangeaBalanceTable::FCreature Creature;
	TWeakPtr<SPangeaBalanceTable> Table;
};

void SPangeaBalanceTable::Construct(const FArguments& Arguments)
{
	using namespace PangeaBalanceTableHelpers;

	Message = LOCTEXT(
		"Help", "Blue is less than half, orange more than twice the middle of the column. Click a heading to sort. Nothing is saved until you press Save.");

	const auto AddColumn = [this](SHeaderRow& Header, const FName Id, const FText& ToolTip, const float Width)
	{
		Header.AddColumn(SHeaderRow::Column(Id)
				.DefaultLabel(FText::FromName(Id))
				.DefaultTooltip(ToolTip)
				.ManualWidth(Width)
				.SortMode_Lambda([this, Id]()
		{
			return GetSortMode(Id);
		}).OnSort(this, &SPangeaBalanceTable::Sort));
	};

	const TSharedRef<SHeaderRow> Header = SNew(SHeaderRow);
	AddColumn(*Header, CreatureColumn, LOCTEXT("CreatureToolTip", "Click a name to open the creature."), NameWidth);
	for (const FPangeaBalanceColumn& Column : PangeaBalanceSheet::GetColumns())
	{
		AddColumn(*Header, Column.Name, FText::FromString(Column.ToolTip), CellWidth);
	}

	const TSharedRef<SListView<FCreature>> Rows = SAssignNew(List, SListView<FCreature>)
													  .ListItemsSource(&Creatures)
													  .SelectionMode(ESelectionMode::None)
													  .HeaderRow(Header)
													  .OnGenerateRow_Lambda([this](const FCreature Creature, const TSharedRef<STableViewBase>& Owner)
	{ return SNew(SPangeaBalanceRow, Owner, Creature, SharedThis(this)); });

	const TSharedRef<SWidget> Buttons = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)[SNew(SButton)
				.Text(LOCTEXT("Save", "Save"))
				.ToolTipText(LOCTEXT("SaveToolTip", "Saves only the assets you changed here."))
				.IsEnabled_Lambda([this]() { return !Changed.IsEmpty(); })
				.OnClicked_Lambda(
					[this]()
	{
		Save();
		return FReply::Handled();
	})]
		+ SHorizontalBox::Slot().AutoWidth()[SNew(SButton)
				.Text(LOCTEXT("Reload", "Reload"))
				.ToolTipText(LOCTEXT("ReloadToolTip", "Looks for new creatures. Your changes stay."))
				.OnClicked_Lambda([this]()
	{
		Reload();
		return FReply::Handled();
	})];

	ChildSlot[SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)[SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]() { return Message; })]
		+ SVerticalBox::Slot().FillHeight(1.0f)[SNew(SScrollBox).Orientation(Orient_Horizontal) + SScrollBox::Slot()[Rows]]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)[Buttons]];
	Reload();
}

TSharedRef<SWidget> SPangeaBalanceTable::MakeCell(const FCreature& Creature, const FName ColumnName)
{
	if (!Creature.IsValid())
	{
		return SNullWidget::NullWidget;
	}

	if (ColumnName == PangeaBalanceTableHelpers::CreatureColumn)
	{
		return SNew(SHyperlink)
			.Text(FText::FromString(Creature->GetName()))
			.OnNavigate_Lambda([Creature]()
		{
			if (Creature.IsValid())
			{
				GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Creature.Get());
			}
		});
	}

	// Columns live as long as the module, so cells may point at them.
	const FPangeaBalanceColumn* const Column = PangeaBalanceSheet::FindColumn(ColumnName);
	if (Column == nullptr || !PangeaBalanceSheet::Get(*Creature, *Column).IsSet())
	{
		return SNullWidget::NullWidget;
	}

	const auto GetValue = [Creature, Column]() { return Creature.IsValid() ? PangeaBalanceSheet::Get(*Creature, *Column) : TOptional<float>(); };
	const TAttribute<FSlateColor> Color = TAttribute<FSlateColor>::CreateSP(this, &SPangeaBalanceTable::GetColor, Creature, *Column);
	if (Column->Source == EPangeaBalanceSource::Health)
	{
		return SNew(STextBlock).ColorAndOpacity(Color).Text_Lambda([GetValue]() { return FText::AsNumber(FMath::RoundToInt(GetValue().Get(0.0f))); });
	}

	const TArray<FString> Sharers = PangeaBalanceSheet::GetSharers(*Creature, *Column);
	const FText ToolTip = Sharers.IsEmpty() ? FText::FromString(Column->ToolTip)
											: FText::Format(LOCTEXT("Shared", "{0}\n\nShared: this also changes {1}."),
												  FText::FromString(Column->ToolTip),
												  FText::FromString(FString::Join(Sharers, TEXT(", "))));
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)[SNew(SNumericEntryBox<float>)
				.MinValue(0.0f)
				.MaxFractionalDigits(3)
				.MinFractionalDigits(0)
				.ToolTipText(ToolTip)
				.Value_Lambda(GetValue)
				.OnValueCommitted_Lambda([this, Creature, Column](const float Value, ETextCommit::Type) { Change(Creature, *Column, Value); })]
		+ SHorizontalBox::Slot()
			  .AutoWidth()
			  .VAlign(VAlign_Center)
			  .Padding(2.0f,
				  0.0f)[SNew(STextBlock).ColorAndOpacity(Color).Text(Sharers.IsEmpty() ? INVTEXT("\u25CF") : INVTEXT("\u25CF\u25CF")).ToolTipText(ToolTip)];
}

void SPangeaBalanceTable::Reload()
{
	Creatures.Reset();
	for (UPangeaCreatureDefinition* const Creature : PangeaCreatorHelpers::GetCreatures())
	{
		Creatures.Add(Creature);
	}

	SortedColumn = PangeaBalanceTableHelpers::CreatureColumn;
	Sort(EColumnSortPriority::Primary, SortedColumn, EColumnSortMode::Ascending);
	UpdateMiddles();
	List->RebuildList();
}

void SPangeaBalanceTable::UpdateMiddles()
{
	Middles.Reset();
	for (const FPangeaBalanceColumn& Column : PangeaBalanceSheet::GetColumns())
	{
		TArray<float> Values;
		for (const FCreature& Creature : Creatures)
		{
			const TOptional<float> Value = Creature.IsValid() ? PangeaBalanceSheet::Get(*Creature, Column) : TOptional<float>();
			if (Value.IsSet())
			{
				Values.Add(*Value);
			}
		}

		if (!Values.IsEmpty())
		{
			Values.Sort();
			Middles.Add(Column.Name, Values[Values.Num() / 2]);
		}
	}
}

void SPangeaBalanceTable::Sort(const EColumnSortPriority::Type Priority, const FName& Column, const EColumnSortMode::Type Mode)
{
	SortedColumn = Column;
	SortMode = Mode;
	const bool bAscending = Mode == EColumnSortMode::Ascending;
	const FPangeaBalanceColumn* const Number = PangeaBalanceSheet::FindColumn(Column);

	// Creatures without the value come last in both directions.
	const auto GetKey = [Number, bAscending](const FCreature& Creature)
	{
		const TOptional<float> Value = Creature.IsValid() && Number != nullptr ? PangeaBalanceSheet::Get(*Creature, *Number) : TOptional<float>();
		return Value.Get(bAscending ? TNumericLimits<float>::Max() : TNumericLimits<float>::Lowest());
	};
	Creatures.StableSort([Number, bAscending, &GetKey](const FCreature& Left, const FCreature& Right)
	{
		if (Number == nullptr)
		{
			const FString LeftName = GetNameSafe(Left.Get());
			const FString RightName = GetNameSafe(Right.Get());
			return bAscending ? LeftName < RightName : RightName < LeftName;
		}

		return bAscending ? GetKey(Left) < GetKey(Right) : GetKey(Right) < GetKey(Left);
	});
	List->RequestListRefresh();
}

EColumnSortMode::Type SPangeaBalanceTable::GetSortMode(const FName Column) const
{
	return Column == SortedColumn ? SortMode : EColumnSortMode::None;
}

void SPangeaBalanceTable::Change(const FCreature Creature, const FPangeaBalanceColumn& Column, const float Value)
{
	// Leaving a cell commits its rounded text, even when nothing was typed. Three digits are off by 0.0005 at most.
	const TOptional<float> Old = Creature.IsValid() ? PangeaBalanceSheet::Get(*Creature, Column) : TOptional<float>();
	if (!Old.IsSet() || FMath::IsNearlyEqual(*Old, Value, 0.0006f))
	{
		return;
	}

	FText Problem;
	UPackage* const Package = PangeaBalanceSheet::Set(*Creature, Column, Value, Problem);
	if (Package == nullptr)
	{
		Message = Problem;
		return;
	}

	Changed.Add(Package);
	UpdateMiddles();
	Message = FText::Format(LOCTEXT("Changed", "{0} assets changed. Press Save to keep them."), Changed.Num());
}

void SPangeaBalanceTable::Save()
{
	TArray<UPackage*> Packages;
	for (const TWeakObjectPtr<UPackage>& Package : Changed)
	{
		if (Package.IsValid())
		{
			Packages.Add(Package.Get());
		}
	}

	if (UEditorLoadingAndSavingUtils::SavePackages(Packages, true))
	{
		Changed.Reset();
		Message = LOCTEXT("Saved", "Saved.");
	}
	else
	{
		Message = LOCTEXT("NotSaved", "Not everything could be saved. Look for assets with a star in the Content Browser.");
	}
}

FSlateColor SPangeaBalanceTable::GetColor(const FCreature Creature, const FPangeaBalanceColumn Column) const
{
	const float* const Middle = Middles.Find(Column.Name);
	const TOptional<float> Value = Creature.IsValid() ? PangeaBalanceSheet::Get(*Creature, Column) : TOptional<float>();
	if (Middle == nullptr || !Value.IsSet())
	{
		return FSlateColor::UseForeground();
	}

	if (*Value > *Middle * PangeaBalanceTableHelpers::OutlierFactor)
	{
		return FAppStyle::Get().GetSlateColor("Colors.AccentOrange");
	}

	return *Value * PangeaBalanceTableHelpers::OutlierFactor < *Middle ? FAppStyle::Get().GetSlateColor("Colors.AccentBlue")
																	   : FSlateColor::UseSubduedForeground();
}

#undef LOCTEXT_NAMESPACE
