#include "UI/PangeaNavPageWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Layout/WidgetPath.h"
#include "Widgets/SViewport.h"

#include "ANSUIPlayerSubsystem.h"

UWidget* UPangeaNavPageWidget::NativeGetDesiredFocusTarget() const
{
	const UUserWidget* const Content = Cast<UUserWidget>(GetWidgetFromName(TEXT("ScreenContent")));
	UWidget* FirstButton = nullptr;

	if (Content != nullptr && Content->WidgetTree != nullptr && FSlateApplication::IsInitialized())
	{
		Content->WidgetTree->ForEachWidgetAndDescendants(
			[&FirstButton](UWidget* Widget)
		{
			const UButton* const Button = FirstButton == nullptr ? Cast<UButton>(Widget) : nullptr;
			const TSharedPtr<SWidget> SlateButton = Button != nullptr ? Button->GetCachedWidget() : nullptr;
			FWidgetPath Path;

			// Only a button with a visible path can take the focus, so buttons in hidden panels do not count.
			if (SlateButton.IsValid() && SlateButton->IsEnabled() && SlateButton->SupportsKeyboardFocus()
				&& FSlateApplication::Get().GeneratePathToWidgetUnchecked(SlateButton.ToSharedRef(), Path, EVisibility::Visible))
			{
				FirstButton = Widget;
			}
		});
	}

	// The Back button of the page. The arrow keys cannot leave it, because it stands alone in the corner.
	return FirstButton != nullptr ? FirstButton : Super::NativeGetDesiredFocusTarget();
}

void UPangeaNavPageWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	// Skips the tick of the ACF page on purpose: that is the part that pulls the focus back to the Back button.
	UCommonActivatableWidget::NativeTick(MyGeometry, InDeltaTime);

	const ULocalPlayer* const LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> SlateUser = LocalPlayer != nullptr ? LocalPlayer->GetSlateUser() : nullptr;

	// ACF switches the navigation of a page off while another page lies on top of it.
	if (!SlateUser.IsValid() || !IsActivated() || !GetNavigationEnabled())
	{
		return;
	}

	const TSharedPtr<SWidget> FocusedWidget = SlateUser->GetFocusedWidget();
	const UGameViewportClient* const Viewport = GetWorld() != nullptr ? GetWorld()->GetGameViewport() : nullptr;
	const bool bOnBackground = FocusedWidget == GetCachedWidget() || (Viewport != nullptr && FocusedWidget == Viewport->GetGameViewportWidget());
	const bool bOnDisabledWidget = FocusedWidget.IsValid() && !FocusedWidget->IsEnabled() && HasFocusedDescendants();

	// After a click on the background or a button that switched itself off, the keys would reach nothing.
	// Focus in any other place, such as a pop-up or an Editor window, is left alone.
	if (!FocusedWidget.IsValid() || bOnBackground || bOnDisabledWidget)
	{
		ResetDefaultFocus();
	}

	HighlightFocusedButton(SlateUser->GetFocusedWidget());
}

void UPangeaNavPageWidget::HighlightFocusedButton(const TSharedPtr<SWidget>& FocusedWidget)
{
	if (LastFocusedWidget == FocusedWidget)
	{
		return;
	}

	LastFocusedWidget = FocusedWidget;

	if (UButton* const Button = HighlightedButton.Get())
	{
		FButtonStyle Style = Button->GetStyle();
		Style.SetNormal(HighlightedButtonBrush);
		Button->SetStyle(Style);
	}

	HighlightedButton = nullptr;

	if (FocusedWidget.IsValid() && HasFocusedDescendants())
	{
		WidgetTree->ForEachWidgetAndDescendants(
			[this, &FocusedWidget](UWidget* Widget)
		{
			UButton* const Button = Cast<UButton>(Widget);

			if (Button != nullptr && Button->GetCachedWidget() == FocusedWidget)
			{
				FButtonStyle Style = Button->GetStyle();
				HighlightedButtonBrush = Style.Normal;
				HighlightedButton = Button;
				Style.SetNormal(Style.Hovered);
				Button->SetStyle(Style);
			}
		});
	}
}

FReply UPangeaNavPageWidget::NativeOnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	TArray<FUIActionTag> Actions;
	UANSUIPlayerSubsystem* const UI = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>() : nullptr;

	if (UI != nullptr)
	{
		UI->TryGetActionsFromKey(InKeyEvent.GetKey(), Actions);
	}

	const bool bIsCancel = Actions.ContainsByPredicate([](const FUIActionTag& Action) { return Action.GetTagName() == TEXT("UI.Action.Cancel"); });

	if (bIsCancel || InKeyEvent.GetKey() == EKeys::Escape)
	{
		RemoveSelf();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(MyGeometry, InKeyEvent);
}
