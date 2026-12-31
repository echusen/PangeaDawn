#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"

#include "ANSNavPageWidget.h"
#include "AUTUIFunctionLibrary.h"
#include "Widgets/AUTBorder.h"
#include "Widgets/AUTTextBlock.h"

// Private presentation implementation shared by the mining screens. Gameplay and
// transfer requests remain on their existing Blueprint-callable widget functions.
struct FMiningUIPresentation
{
	/** Closes the screen: removes the hosting ANS navigation page when there is one, otherwise the widget itself. */
	static void Close(UUserWidget* Content)
	{
		if (UANSNavPageWidget* Page = Content->GetTypedOuter<UANSNavPageWidget>())
		{
			Page->RemoveSelf();
		}
		else
		{
			Content->RemoveFromParent();
		}
	}

	/** Creates a wrapping text block with the default UI style, or the highlight style for sizes of 22 and above. */
	static UAUTTextBlock* Text(UWidgetTree* Tree, FName Name, int32 Size = 18)
	{
		UAUTTextBlock* const Result = Tree->ConstructWidget<UAUTTextBlock>(UAUTTextBlock::StaticClass(), Name);
		Result->SetStyle(FGameplayTag::RequestGameplayTag(Size >= 22 ? TEXT("UIStyle.Text.Highlight") : TEXT("UIStyle.Text.Default")));
		Result->SetFontSize(Size);
		Result->SetAutoWrapText(true);

		return Result;
	}

	/** Creates the centered one-line text of a button. */
	static UAUTTextBlock* ButtonLabel(UWidgetTree* Tree, FName Name)
	{
		UAUTTextBlock* const Result = Text(Tree, Name, 16);
		Result->SetStyle(FGameplayTag::RequestGameplayTag(TEXT("UIStyle.Text.BigOutline")));
		Result->SetAutoWrapText(false); // A label that changes would wrap at the width of the old one.
		Result->SetJustification(ETextJustify::Center);

		return Result;
	}

	/** Applies the default UI button style, when that style is registered. */
	static void Button(UButton* Button)
	{
		FAUTButtonStyle Style;

		if (UAUTUIFunctionLibrary::TryGetButtonStyle(FGameplayTag::RequestGameplayTag(TEXT("UIStyle.Button.Default")), Style))
		{
			Style.ButtonStyle.SetNormalPadding(FMargin(16.f, 8.f));
			Style.ButtonStyle.SetPressedPadding(FMargin(16.f, 9.f, 16.f, 7.f));
			Button->SetStyle(Style.ButtonStyle);
		}
	}

	/** Puts Content in a thin-lined card that groups it inside the window. */
	static UAUTBorder* Card(UWidgetTree* Tree, UWidget* Content)
	{
		UAUTBorder* const Result = Tree->ConstructWidget<UAUTBorder>();
		Result->SetStyle(FGameplayTag::RequestGameplayTag(TEXT("UIStyle.Background.ItemSlot")));
		Result->SetPadding(FMargin(14.f, 10.f));
		Result->SetContent(Content);

		return Result;
	}

	/** Builds the centered, size-limited window frame as the tree's root and returns the panel that takes the content. */
	static UAUTBorder* Screen(UWidgetTree* Tree, float MinWidth = 640.f)
	{
		UOverlay* const Root = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("ScreenRoot"));
		Tree->RootWidget = Root;
		USizeBox* const Bounds = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ScreenBounds"));
		Bounds->SetMinDesiredWidth(MinWidth); // Wrapping text has no width of its own and would collapse the window.
		Bounds->SetMaxDesiredWidth(880.f);
		Bounds->SetMaxDesiredHeight(780.f);
		UOverlaySlot* const Slot = Root->AddChildToOverlay(Bounds);
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetVerticalAlignment(VAlign_Center);
		Slot->SetPadding(FMargin(32.f));
		UAUTBorder* const Panel = Tree->ConstructWidget<UAUTBorder>(UAUTBorder::StaticClass(), TEXT("RootBorder"));
		Panel->SetStyle(FGameplayTag::RequestGameplayTag(TEXT("UIStyle.Background.Window")));
		Panel->SetPadding(FMargin(24.f));
		Bounds->SetContent(Panel);

		return Panel;
	}

	/** Wraps Content in a scroll box and makes that the panel's content. */
	static void ScrollContent(UWidgetTree* Tree, UAUTBorder* Panel, UWidget* Content)
	{
		UScrollBox* const Scroll = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("ScreenScroll"));
		Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
		Panel->SetContent(Scroll);
		Scroll->AddChild(Content);
	}
};
