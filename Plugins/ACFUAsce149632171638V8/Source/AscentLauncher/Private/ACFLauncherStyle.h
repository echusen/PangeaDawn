// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateTypes.h"

struct FCompositeFont;

/**
 * The look of the launcher shop: the colours, type and shapes of the Dark Tower website (dark stone, gilt, bone), so the shop
 * inside the Editor and the store in the browser read as one place. Everything the panel draws takes its brushes from here;
 * they live as long as the module, because Slate keeps pointers to them.
 */
struct FACFLauncherStyle
{
	static const FACFLauncherStyle& Get();

	/** A picture or font that ships with the plugin, under Resources/Launcher. */
	static FString ResourceFile(const TCHAR* Name);

	/** The display face (titles, prices, labels). Falls back to the Editor's bold face if the font file is missing. */
	FSlateFontInfo Display(float Size, int32 LetterSpacing = 0) const;
	FSlateFontInfo Body(float Size) const;
	FSlateFontInfo BodyBold(float Size) const;

	// Colours, as on the website.
	FLinearColor Page;
	FLinearColor Bar;
	FLinearColor Card;
	FLinearColor Raised;
	FLinearColor Line;
	FLinearColor LineStrong;
	FLinearColor Gilt;
	FLinearColor GiltBright;
	FLinearColor GiltPale;
	FLinearColor Bone;
	FLinearColor BoneSoft;
	FLinearColor BoneMuted;
	FLinearColor BoneFaint;
	FLinearColor Rust;
	FLinearColor Green;
	FLinearColor GreenBright;
	/** Text on a gilt button. */
	FLinearColor Ink;

	FSlateColorBrush PageBrush;
	FSlateColorBrush BarBrush;
	FSlateColorBrush LineBrush;
	FSlateColorBrush GiltLineBrush;
	FSlateColorBrush GiltBrush;

	FSlateRoundedBoxBrush CardBrush;
	FSlateRoundedBoxBrush CardHoverBrush;
	FSlateRoundedBoxBrush CardOwnedBrush;
	FSlateRoundedBoxBrush CardOwnedHoverBrush;
	/** Drawn over a banner: only the outline, so the picture shows through. */
	FSlateRoundedBoxBrush BannerFrameBrush;
	FSlateRoundedBoxBrush PictureEmptyBrush;
	FSlateRoundedBoxBrush UnlockBrush;
	FSlateRoundedBoxBrush MetaBrush;
	FSlateRoundedBoxBrush ChipBrush;
	FSlateRoundedBoxBrush BadgeGiltBrush;
	FSlateRoundedBoxBrush BadgeGreenBrush;
	FSlateRoundedBoxBrush BadgeRustBrush;
	FSlateRoundedBoxBrush BadgeDarkBrush;
	FSlateRoundedBoxBrush DotBrush;

	/** Buy, upgrade, sign in: the one thing the page wants pressed. */
	FButtonStyle PrimaryButton;
	/** Install and update: the account already has it. */
	FButtonStyle OwnedButton;
	/** Everything secondary. */
	FButtonStyle GhostButton;
	FProgressBarStyle Progress;

private:
	FACFLauncherStyle();
	/** The display face read from the plugin's font file; null when the file is missing. */
	TSharedPtr<const FCompositeFont> DisplayFont;
};
