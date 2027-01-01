#pragma once

#include "CoreMinimal.h"

#include "Widgets/SCompoundWidget.h"

class FPangeaDevCheats;
class SSearchableComboBox;
class SWrapBox;
enum class EPangeaDevToggle : uint8;

/** The dev menu tab: buttons and checkboxes for the running play session. All game code is in FPangeaDevCheats. */
class SPangeaDevMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPangeaDevMenu)
	{
	}
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments, const TSharedRef<FPangeaDevCheats>& InCheats);

private:
	using FOptions = TArray<TSharedPtr<FString>>;

	TSharedRef<SWidget> MakeSetupSection();
	TSharedRef<SWidget> MakePlayerSection();
	TSharedRef<SWidget> MakeTargetSection();
	TSharedRef<SWidget> MakeCreatureSection();
	TSharedRef<SWidget> MakeItemSection();
	TSharedRef<SWidget> MakeQuestSection();
	TSharedRef<SWidget> MakeWorldSection();
	TSharedRef<SWidget> MakeDebugSection();

	/** A folding section with a title. */
	static TSharedRef<SWidget> MakeSection(const FString& Title, const TSharedRef<SWidget>& Content);

	void AddButton(const TSharedRef<SWrapBox>& Box, const FString& Label, const FString& ToolTip, TFunction<void(FPangeaDevCheats&)> Action);
	void AddToggle(const TSharedRef<SWrapBox>& Box, const FString& Label, const FString& ToolTip, EPangeaDevToggle Toggle);
	void AddCalls(const TSharedRef<SWrapBox>& Box, FStringView Section);
	void AddVariables(const TSharedRef<SWrapBox>& Box, FStringView Section);

	/** A drop-down with a search field. Fill runs each time it opens, because most lists need a running game. */
	TSharedRef<SWidget> MakePicker(FOptions& Options, TSharedPtr<SSearchableComboBox>& OutPicker, const FString& Hint, void (*Fill)(FOptions&));

	static FString GetPicked(const TSharedPtr<SSearchableComboBox>& Picker);
	static void FillCreatures(FOptions& Options);
	static void FillPlaces(FOptions& Options);
	static void FillItems(FOptions& Options);
	static void FillQuests(FOptions& Options);
	static void FillWorldStates(FOptions& Options);

	TSharedPtr<FPangeaDevCheats> Cheats;

	FOptions CreatureOptions;
	FOptions PlaceOptions;
	FOptions ItemOptions;
	FOptions QuestOptions;
	FOptions WorldStateOptions;
	TSharedPtr<SSearchableComboBox> CreaturePicker;
	TSharedPtr<SSearchableComboBox> PlacePicker;
	TSharedPtr<SSearchableComboBox> ItemPicker;
	TSharedPtr<SSearchableComboBox> QuestPicker;
	TSharedPtr<SSearchableComboBox> WorldStatePicker;
	int32 ItemQuantity = 1;
	int32 WorldStateValue = 1;
};
