// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFLauncherStyle.h"
#include "Fonts/CompositeFont.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

namespace
{
	FLinearColor Hex(const TCHAR* Value, float Alpha = 1.0f)
	{
		FLinearColor Color = FLinearColor::FromSRGBColor(FColor::FromHex(Value));
		Color.A = Alpha;
		return Color;
	}

	const FLinearColor Clear(0.0f, 0.0f, 0.0f, 0.0f);
	const float CardRadius = 6.0f;
	const float ButtonRadius = 4.0f;

	FButtonStyle Button(const FLinearColor& Normal, const FLinearColor& Hovered, const FLinearColor& Pressed, const FLinearColor& Disabled,
		const FLinearColor& Outline, const FLinearColor& OutlineHovered, float OutlineWidth)
	{
		return FButtonStyle()
			.SetNormal(FSlateRoundedBoxBrush(Normal, ButtonRadius, Outline, OutlineWidth))
			.SetHovered(FSlateRoundedBoxBrush(Hovered, ButtonRadius, OutlineHovered, OutlineWidth))
			.SetPressed(FSlateRoundedBoxBrush(Pressed, ButtonRadius, OutlineHovered, OutlineWidth))
			.SetDisabled(FSlateRoundedBoxBrush(Disabled, ButtonRadius, Outline.CopyWithNewOpacity(Outline.A * 0.4f), OutlineWidth))
			.SetNormalPadding(FMargin(0.0f))
			.SetPressedPadding(FMargin(0.0f, 1.0f, 0.0f, 0.0f));
	}
}

const FACFLauncherStyle& FACFLauncherStyle::Get()
{
	static const FACFLauncherStyle Instance;
	return Instance;
}

FString FACFLauncherStyle::ResourceFile(const TCHAR* Name)
{
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT(UE_PLUGIN_NAME));
	return Plugin.IsValid() ? FPaths::ConvertRelativePathToFull(Plugin->GetBaseDir() / TEXT("Resources/Launcher") / Name) : FString();
}

FACFLauncherStyle::FACFLauncherStyle()
	: Page(Hex(TEXT("#0a0907")))
	, Bar(Hex(TEXT("#110f0b")))
	, Card(Hex(TEXT("#181510")))
	, Raised(Hex(TEXT("#201b15")))
	, Line(Hex(TEXT("#342c21")))
	, LineStrong(Hex(TEXT("#483d2d")))
	, Gilt(Hex(TEXT("#c3a25c")))
	, GiltBright(Hex(TEXT("#d8bd80")))
	, GiltPale(Hex(TEXT("#f4e8c8")))
	, Bone(Hex(TEXT("#f2ebdb")))
	, BoneSoft(Hex(TEXT("#ddd1b9")))
	, BoneMuted(Hex(TEXT("#b3a585")))
	, BoneFaint(Hex(TEXT("#877a60")))
	, Rust(Hex(TEXT("#c06a47")))
	, Green(Hex(TEXT("#435a4c")))
	, GreenBright(Hex(TEXT("#7e9685")))
	, Ink(Hex(TEXT("#110f0b")))
	, PageBrush(Page)
	, BarBrush(Bar)
	, LineBrush(Line)
	, GiltLineBrush(Hex(TEXT("#5a461c")))
	, GiltBrush(Gilt)
	, CardBrush(Card, CardRadius, Line, 1.0f)
	, CardHoverBrush(Raised, CardRadius, Hex(TEXT("#a4823e")), 1.0f)
	, CardOwnedBrush(Card, CardRadius, Hex(TEXT("#5a461c")), 1.0f)
	, CardOwnedHoverBrush(Raised, CardRadius, Gilt, 1.0f)
	, BannerFrameBrush(Clear, CardRadius, LineStrong, 1.0f)
	, PictureEmptyBrush(Raised, FVector4(CardRadius, CardRadius, 0.0f, 0.0f))
	, UnlockBrush(Hex(TEXT("#110f0b")), 3.0f, Line, 1.0f)
	, MetaBrush(Hex(TEXT("#0a0907"), 0.82f), 3.0f)
	, ChipBrush(Card, 14.0f, LineStrong, 1.0f)
	, BadgeGiltBrush(Gilt, 3.0f)
	, BadgeGreenBrush(Green, 3.0f, GreenBright.CopyWithNewOpacity(0.6f), 1.0f)
	, BadgeRustBrush(Rust, 3.0f)
	, BadgeDarkBrush(Hex(TEXT("#0a0907"), 0.86f), 3.0f, LineStrong, 1.0f)
	, DotBrush(Gilt, 3.0f)
{
	const FString DisplayFontFile = ResourceFile(TEXT("Cinzel-Bold.ttf"));
	if (FPaths::FileExists(DisplayFontFile))
	{
		// Read straight from the file: the face holds no Unreal object, so nothing here needs keeping alive for the garbage collector.
		DisplayFont = MakeShared<FCompositeFont>(FName(TEXT("Bold")), DisplayFontFile, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}

	PrimaryButton = Button(Gilt, GiltBright, Hex(TEXT("#a4823e")), Hex(TEXT("#5a461c")), Clear, Clear, 0.0f);
	OwnedButton = Button(Green, Hex(TEXT("#55705f")), Hex(TEXT("#384c40")), Hex(TEXT("#2a332d")), GreenBright.CopyWithNewOpacity(0.55f), GreenBright, 1.0f);
	GhostButton = Button(Clear, Hex(TEXT("#c3a25c"), 0.12f), Hex(TEXT("#c3a25c"), 0.2f), Clear, Hex(TEXT("#5a461c")), Gilt, 1.0f);

	Progress = FProgressBarStyle()
		.SetBackgroundImage(FSlateRoundedBoxBrush(Hex(TEXT("#0a0907")), 3.0f, Line, 1.0f))
		.SetFillImage(FSlateRoundedBoxBrush(Gilt, 3.0f))
		.SetMarqueeImage(FSlateRoundedBoxBrush(Hex(TEXT("#a4823e")), 3.0f));
}

FSlateFontInfo FACFLauncherStyle::Display(float Size, int32 LetterSpacing) const
{
	FSlateFontInfo Font = DisplayFont.IsValid() ? FSlateFontInfo(DisplayFont, Size, FName(TEXT("Bold"))) : FCoreStyle::GetDefaultFontStyle("Bold", Size);
	Font.LetterSpacing = LetterSpacing;
	return Font;
}

FSlateFontInfo FACFLauncherStyle::Body(float Size) const
{
	return FCoreStyle::GetDefaultFontStyle("Regular", Size);
}

FSlateFontInfo FACFLauncherStyle::BodyBold(float Size) const
{
	return FCoreStyle::GetDefaultFontStyle("Bold", Size);
}
