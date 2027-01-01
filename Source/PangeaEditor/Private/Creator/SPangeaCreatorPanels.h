#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

#include "Creator/PangeaCreatorRequests.h"

class IDetailsView;
class SBox;

/** Pages that ask for a creature one topic at a time and then make it. */
class SPangeaNewCreatureWizard : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPangeaNewCreatureWizard)
	{
	}
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

private:
	void StartOver();
	void Create();
	void Review();
	TSharedRef<SWidget> MakePage(const FText& Title, const FText& Help, FName Category);
	TSharedRef<SWidget> MakeReviewPage();

	TStrongObjectPtr<UPangeaNewCreature> Request;
	TSharedPtr<SBox> Content;

	/** Result of the last review, so the check does not run every frame. */
	TArray<FText> Problems;
	TArray<FText> Hints;
};

/** One page that copies an asset of any system under a new name. */
class SPangeaNewFromTemplatePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPangeaNewFromTemplatePanel)
	{
	}
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

private:
	void StartOver();
	void Create();

	TStrongObjectPtr<UPangeaNewFromTemplate> Request;
	TSharedPtr<SBox> Content;
	FText Message;
};

/** Places creatures, spawners and other actors where the level view looks. */
class SPangeaPlacePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPangeaPlacePanel)
	{
	}
	/** What to place first. Empty: a new, empty request. */
	SLATE_ARGUMENT(UPangeaPlacement*, Placement)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

private:
	void Place();

	TStrongObjectPtr<UPangeaPlacement> Request;
	FText Message;
};

/** Removes something the menu made, after showing what goes with it. */
class SPangeaRemovePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPangeaRemovePanel)
	{
	}
	SLATE_END_ARGS()

	void Construct(const FArguments& Arguments);

private:
	void Review();
	void Remove();

	TStrongObjectPtr<UPangeaRemoval> Request;
	FText Message;
	bool bCanRemove = false;
};
