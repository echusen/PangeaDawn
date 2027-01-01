#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

#include "Creator/PangeaBalanceSheet.h"

class UPackage;
class UPangeaCreatureDefinition;

/** All creatures side by side. Values that are far from the middle of their column are coloured. */
class SPangeaBalanceTable : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPangeaBalanceTable)
	{
	}
	SLATE_END_ARGS()

	using FCreature = TWeakObjectPtr<UPangeaCreatureDefinition>;

	void Construct(const FArguments& Arguments);

	/** Cell of one creature, for the row widget. */
	TSharedRef<SWidget> MakeCell(const FCreature& Creature, FName ColumnName);

private:
	void Reload();
	void UpdateMiddles();
	void Sort(EColumnSortPriority::Type Priority, const FName& Column, EColumnSortMode::Type Mode);
	void Change(FCreature Creature, const FPangeaBalanceColumn& Column, float Value);
	void Save();
	EColumnSortMode::Type GetSortMode(FName Column) const;
	FSlateColor GetColor(FCreature Creature, FPangeaBalanceColumn Column) const;

	TArray<FCreature> Creatures;
	TSharedPtr<SListView<FCreature>> List;

	/** Median of each column. */
	TMap<FName, float> Middles;
	TSet<TWeakObjectPtr<UPackage>> Changed;
	FName SortedColumn;
	EColumnSortMode::Type SortMode = EColumnSortMode::None;
	FText Message;
};
