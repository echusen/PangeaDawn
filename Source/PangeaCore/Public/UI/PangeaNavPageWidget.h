#pragma once

#include "CoreMinimal.h"
#include "ANSNavPageWidget.h"

#include "PangeaNavPageWidget.generated.h"

class UButton;

/**
 * Parent of every Pangea page that shows a feature widget named "ScreenContent".
 * The ACF page only knows its own buttons: it pulls the focus out of the content again and needs a navbar for the back
 * keys. This page starts the focus in the content, highlights the focused button and closes on the back keys.
 */
UCLASS(Abstract)
class PANGEACORE_API UPangeaNavPageWidget : public UANSNavPageWidget
{
	GENERATED_BODY()

protected:
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	/** Gives the button that owns the focused Slate widget its hovered look and restores the previous button. */
	void HighlightFocusedButton(const TSharedPtr<SWidget>& FocusedWidget);

	/** Focused widget of the last tick, to look for the button only when the focus moves. */
	TWeakPtr<SWidget> LastFocusedWidget;

	UPROPERTY(Transient)
	TWeakObjectPtr<UButton> HighlightedButton;

	/** Normal look of the highlighted button. */
	UPROPERTY(Transient)
	FSlateBrush HighlightedButtonBrush;
};
