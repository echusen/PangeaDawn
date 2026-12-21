// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "SACFLauncherPanel.h"
#include "ACFLauncherClient.h"
#include "ACFLauncherInstaller.h"
#include "ACFLauncherStyle.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformMisc.h"
#include "Misc/MessageDialog.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SACFLauncherPanel"

namespace
{
	// The page: a margin, then cards in as many columns as fit, never narrower than MinCardWidth.
	const float PagePad = 28.0f;
	const float Gap = 18.0f;
	const float MinCardWidth = 280.0f;
	const float MinPlanWidth = 240.0f;
	const float MaxContentWidth = 1500.0f;
	const float ScrollBarRoom = 14.0f;
	const float DefaultPanelWidth = 1100.0f;
	const float Radius = 6.0f;
	// Room left on the disk after the download, so the file never fills it to the last byte.
	const uint64 FreeSpaceMargin = 256ull * 1024ull * 1024ull;
	const FVector4 NoCorners(0.0, 0.0, 0.0, 0.0);

	FText SizeText(int64 Bytes)
	{
		return FText::AsMemory(static_cast<uint64>(FMath::Max<int64>(Bytes, 0)), EMemoryUnitStandard::SI);
	}

	FSlateFontInfo Spaced(FSlateFontInfo Font, int32 LetterSpacing)
	{
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	TSharedRef<STextBlock> Label(const FText& Text, const FSlateFontInfo& Font, const FLinearColor& Color, bool bWrap = false)
	{
		return SNew(STextBlock).Text(Text).Font(Font).ColorAndOpacity(FSlateColor(Color)).AutoWrapText(bWrap);
	}

	/** Wrapped text that ends with "..." after MaxHeight instead of pushing the card taller. */
	TSharedRef<SWidget> Paragraph(const FText& Text, const FSlateFontInfo& Font, const FLinearColor& Color, float MaxHeight)
	{
		return SNew(SBox).MaxDesiredHeight(MaxHeight)
			[
				SNew(STextBlock).Text(Text).Font(Font).ColorAndOpacity(FSlateColor(Color)).AutoWrapText(true)
				.OverflowPolicy(ETextOverflowPolicy::MultilineEllipsis)
				.ToolTipText(Text)
			];
	}

	TSharedRef<SWidget> Badge(const FText& Text, const FSlateBrush* Brush, const FLinearColor& Color)
	{
		const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
		return SNew(SBorder).BorderImage(Brush).Padding(FMargin(8.0f, 3.0f)).Visibility(EVisibility::HitTestInvisible)
			[
				Label(Text, Spaced(Style.BodyBold(7.5f), 140), Color)
			];
	}

	TSharedRef<SButton> ShopButton(const FButtonStyle& ButtonStyle, const FText& Text, const FLinearColor& TextColor, const FText& Tip, FOnClicked Clicked, bool bLarge = false)
	{
		const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
		return SNew(SButton)
			.ButtonStyle(&ButtonStyle)
			.ContentPadding(bLarge ? FMargin(28.0f, 11.0f) : FMargin(18.0f, 8.0f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Cursor(EMouseCursor::Hand)
			.ToolTipText(Tip)
			.OnClicked(Clicked)
			[
				Label(Text, Style.BodyBold(bLarge ? 10.5f : 9.5f), TextColor)
			];
	}

	TSharedRef<SWidget> Rule(const FSlateBrush* Brush)
	{
		return SNew(SBox).HeightOverride(1.0f)
			[
				SNew(SImage).Image(Brush)
			];
	}

	TSharedRef<SWidget> SectionHeader(const FText& Title, const FText& Subtitle)
	{
		const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				Label(Title, Style.Display(15.0f, 140), Style.GiltBright)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
			[
				Label(Subtitle, Style.Body(9.5f), Style.BoneFaint, true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 16.0f)
			[
				Rule(&Style.LineBrush)
			];
	}

	/** A veil that fades from one side to the other: it keeps the text on a banner readable and lets the picture show beside it. */
	class SACFLauncherVeil : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SACFLauncherVeil)
			: _Color(FLinearColor::Black)
			, _Start(1.0f)
			, _Middle(0.7f)
			, _End(0.0f)
			, _Corners(0.0f, 0.0f, 0.0f, 0.0f)
		{
			_Visibility = EVisibility::HitTestInvisible;
		}
			SLATE_ARGUMENT(FLinearColor, Color)
			/** How opaque the veil is at the left edge, halfway and at the right edge. */
			SLATE_ARGUMENT(float, Start)
			SLATE_ARGUMENT(float, Middle)
			SLATE_ARGUMENT(float, End)
			SLATE_ARGUMENT(FVector4f, Corners)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Color = InArgs._Color;
			Start = InArgs._Start;
			Middle = InArgs._Middle;
			End = InArgs._End;
			Corners = InArgs._Corners;
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
			int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FVector2f Size = AllottedGeometry.GetLocalSize();
			TArray<FSlateGradientStop> Stops;
			Stops.Emplace(FVector2f(0.0f, 0.0f), Color.CopyWithNewOpacity(Start));
			Stops.Emplace(FVector2f(Size.X * 0.5f, 0.0f), Color.CopyWithNewOpacity(Middle));
			Stops.Emplace(FVector2f(Size.X, 0.0f), Color.CopyWithNewOpacity(End));
			// Orient_Vertical: the bands are vertical, so the fade runs left to right.
			FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(Stops), Orient_Vertical, ESlateDrawEffect::None, Corners);
			return LayerId;
		}

	private:
		FLinearColor Color = FLinearColor::Black;
		float Start = 1.0f;
		float Middle = 0.7f;
		float End = 0.0f;
		FVector4f Corners = FVector4f(0.0f, 0.0f, 0.0f, 0.0f);
	};
}

void SACFLauncherPanel::Construct(const FArguments& InArgs, TSharedRef<FACFLauncherClient> InClient)
{
	Client = InClient;
	ChangedHandle = Client->Changed.AddSP(this, &SACFLauncherPanel::Rebuild);
	// A sign-in or a load started before the tab was closed is still running: show it instead of starting over.
	const EACFLauncherState State = Client->GetState();
	if (State == EACFLauncherState::SigningIn || State == EACFLauncherState::Loading) { Rebuild(); }
	else { Client->Refresh(); }
}

SACFLauncherPanel::~SACFLauncherPanel()
{
	if (Client.IsValid()) { Client->Changed.Remove(ChangedHandle); }
}

void SACFLauncherPanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	const float Width = FMath::FloorToFloat(Size.X);
	const float Height = FMath::FloorToFloat(Size.Y);
	if (Width <= 0.0f || Height <= 0.0f) { return; }
	// The shop scrolls, so only its width matters; the sign-in page fills the tab, so its picture follows the height too.
	const bool bFillsTab = Client.IsValid() && Client->GetState() != EACFLauncherState::Ready;
	const bool bWidthChanged = FMath::Abs(Width - LayoutWidth) >= 2.0f;
	const bool bHeightChanged = FMath::Abs(Height - LayoutHeight) >= 2.0f;
	LayoutWidth = bWidthChanged ? Width : LayoutWidth;
	LayoutHeight = bHeightChanged ? Height : LayoutHeight;
	if (bWidthChanged || (bHeightChanged && bFillsTab)) { Rebuild(); }
}

void SACFLauncherPanel::Rebuild()
{
	// A picture arriving, a download ending or a new width lays the page out again; the person stays where they were reading.
	const float Offset = Scroll.IsValid() ? Scroll->GetScrollOffset() : 0.0f;
	Scroll.Reset();
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(&FACFLauncherStyle::Get().PageBrush)
		.Padding(0.0f)
		[
			Client->GetState() == EACFLauncherState::Ready ? BuildShop() : BuildGate()
		]
	];
	if (Scroll.IsValid()) { Scroll->SetScrollOffset(Offset); }
}

// --------------------------------------------------------------------------------------------------------------------- sign-in

// Everything the person sees before the account is signed in and the shop has arrived. Nothing else is shown here.
TSharedRef<SWidget> SACFLauncherPanel::BuildGate()
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const EACFLauncherState State = Client->GetState();
	const TSharedPtr<FACFLauncherClient> Shared = Client;
	const float BoxWidth = FMath::Clamp((LayoutWidth > 0.0f ? LayoutWidth : DefaultPanelWidth) - 2.0f * PagePad, 260.0f, 460.0f);

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	const FVector2D LogoSize(184.0, 70.0);
	if (const FSlateBrush* Logo = PictureBrush(FACFLauncherStyle::ResourceFile(TEXT("DarkTowerLogo.png")), TEXT("gate"), LogoSize, NoCorners))
	{
		Column->AddSlot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SBox).WidthOverride(LogoSize.X).HeightOverride(LogoSize.Y)
			[
				SNew(SImage).Image(Logo)
			]
		];
	}
	Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 14.0f, 0.0f, 0.0f)
	[
		Label(LOCTEXT("GateTitle", "LAUNCHER"), Style.Display(18.0f, 420), Style.GiltBright)
	];
	Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 14.0f, 0.0f, 0.0f)
	[
		SNew(SBox).WidthOverride(56.0f)
		[
			Rule(&Style.GiltBrush)
		]
	];
	Column->AddSlot().AutoHeight().Padding(0.0f, 18.0f, 0.0f, 0.0f)
	[
		SNew(STextBlock).Text(LOCTEXT("GatePitch", "Sample projects and extensions for your game, ready to install into this project."))
		.Font(Style.Body(10.5f)).ColorAndOpacity(FSlateColor(Style.BoneSoft)).AutoWrapText(true).Justification(ETextJustify::Center)
	];
	if (!Client->GetStatusText().IsEmpty())
	{
		Column->AddSlot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Text(FText::FromString(Client->GetStatusText())).Font(Style.Body(10.0f))
			.ColorAndOpacity(FSlateColor(State == EACFLauncherState::Failed ? Style.Rust : Style.BoneMuted))
			.AutoWrapText(true).Justification(ETextJustify::Center)
		];
	}

	if (State == EACFLauncherState::SignedOut)
	{
		Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 22.0f, 0.0f, 0.0f)
		[
			ShopButton(Style.PrimaryButton, LOCTEXT("SignIn", "Sign in"), Style.Ink, LOCTEXT("SignInTip", "Opens the sign-in page in your browser."),
				FOnClicked::CreateLambda([Shared]() { Shared->SignIn(); return FReply::Handled(); }), true)
		];
	}
	else if (State == EACFLauncherState::SigningIn)
	{
		Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 22.0f, 0.0f, 0.0f)
		[
			ShopButton(Style.GhostButton, LOCTEXT("CancelSignIn", "Cancel"), Style.GiltBright, LOCTEXT("CancelSignInTip", "Stop waiting for the sign-in."),
				FOnClicked::CreateLambda([Shared]() { Shared->CancelSignIn(); return FReply::Handled(); }))
		];
	}
	else if (State == EACFLauncherState::Failed)
	{
		Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 22.0f, 0.0f, 0.0f)
		[
			ShopButton(Style.PrimaryButton, LOCTEXT("TryAgain", "Try again"), Style.Ink, LOCTEXT("TryAgainTip", "Open the shop again."),
				FOnClicked::CreateLambda([Shared]() { Shared->Refresh(); return FReply::Handled(); }), true)
		];
	}
	else
	{
		// Loading: a bar that moves until the shop is here.
		Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 22.0f, 0.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(200.0f).HeightOverride(5.0f)
			[
				SNew(SProgressBar).Style(&Style.Progress)
			]
		];
	}

	// The art fills the tab behind a veil; the sign-in sits on it in a framed box.
	const TSharedRef<SOverlay> Gate = SNew(SOverlay);
	if (LayoutWidth > 0.0f && LayoutHeight > 0.0f)
	{
		if (const FSlateBrush* Art = PictureBrush(FACFLauncherStyle::ResourceFile(TEXT("Welcome.jpg")), TEXT("gate"), FVector2D(LayoutWidth, LayoutHeight), NoCorners, FVector2D(0.5, 0.3)))
		{
			Gate->AddSlot()
			[
				SNew(SImage).Image(Art)
			];
			Gate->AddSlot()
			[
				SNew(SACFLauncherVeil).Color(Style.Page).Start(0.8f).Middle(0.62f).End(0.8f)
			];
		}
	}
	Gate->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(PagePad)
	[
		SNew(SBox).WidthOverride(BoxWidth)
		[
			SNew(SBorder)
			.BorderImage(&Style.CardOwnedBrush)
			.Padding(FMargin(36.0f, 34.0f, 36.0f, 38.0f))
			[
				Column
			]
		]
	];
	return Gate;
}

// ------------------------------------------------------------------------------------------------------------------------ shop

TSharedRef<SWidget> SACFLauncherPanel::BuildShop()
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const float PanelWidth = LayoutWidth > 0.0f ? LayoutWidth : DefaultPanelWidth;
	const float ContentWidth = FMath::Clamp(PanelWidth - 2.0f * PagePad - ScrollBarRoom, 300.0f, MaxContentWidth);
	const TArray<TSharedPtr<FACFLauncherItem>>& Items = Client->GetItems();

	// As many columns as fit, but no more than the fullest shelf holds (and never fewer than three on a wide page), so a short
	// shelf fills the row with bigger pictures instead of leaving half of it empty. Both shelves share the count, so they line up.
	int32 Samples = 0;
	for (const TSharedPtr<FACFLauncherItem>& Item : Items) { Samples += Item->IsSample() ? 1 : 0; }
	const int32 FullestShelf = FMath::Max3(Samples, Items.Num() - Samples, 3);
	const int32 Columns = FMath::Clamp(FMath::FloorToInt32((ContentWidth + Gap) / (MinCardWidth + Gap)), 1, FMath::Min(FullestShelf, 5));
	const float CardWidth = FMath::FloorToFloat((ContentWidth - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns));

	const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);

	// The banner: the item the cloud features; failing that the first one there is to buy; failing that the first one.
	TSharedPtr<FACFLauncherItem> Featured;
	for (const TSharedPtr<FACFLauncherItem>& Item : Items)
	{
		if (Item->bFeatured) { Featured = Item; break; }
	}
	for (int32 Index = 0; !Featured.IsValid() && Index < Items.Num(); ++Index)
	{
		if (!Items[Index]->bOwned) { Featured = Items[Index]; }
	}
	if (!Featured.IsValid() && Items.Num() > 0) { Featured = Items[0]; }
	Page->AddSlot().AutoHeight()
	[
		Featured.IsValid() ? BuildHero(Featured, ContentWidth) : BuildEmptyShop(ContentWidth)
	];

	bool bAnyLocked = false;
	const auto AddSection = [this, &Page, &Items, &bAnyLocked, Columns, CardWidth](const FText& Title, const FText& Subtitle, bool bSamples)
	{
		TArray<TSharedPtr<FACFLauncherItem>> Section;
		for (const TSharedPtr<FACFLauncherItem>& Item : Items)
		{
			if (Item->IsSample() != bSamples) { continue; }
			Section.Add(Item);
			bAnyLocked |= !Item->bOwned;
		}
		if (Section.IsEmpty()) { return; }
		Page->AddSlot().AutoHeight().Padding(0.0f, 36.0f, 0.0f, 0.0f)
		[
			SectionHeader(Title, Subtitle)
		];
		for (int32 Start = 0; Start < Section.Num(); Start += Columns)
		{
			// One row is one box, so its cards are all as tall as the tallest and their buttons line up.
			const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
			for (int32 Index = Start; Index < FMath::Min(Start + Columns, Section.Num()); ++Index)
			{
				Row->AddSlot().AutoWidth().Padding(Index == Start ? 0.0f : Gap, 0.0f, 0.0f, 0.0f)
				[
					BuildItemCard(Section[Index], CardWidth)
				];
			}
			Page->AddSlot().AutoHeight().Padding(0.0f, Start == 0 ? 0.0f : Gap, 0.0f, 0.0f)
			[
				Row
			];
		}
	};
	AddSection(LOCTEXT("Samples", "SAMPLE PROJECTS"), LOCTEXT("SamplesText", "Ready-made projects you can install into this project and build on."), true);
	AddSection(LOCTEXT("Extensions", "EXTENSIONS"), LOCTEXT("ExtensionsText", "Add-ons that drop into this project's Content folder."), false);

	if (bAnyLocked)
	{
		Page->AddSlot().AutoHeight().Padding(0.0f, 16.0f, 0.0f, 0.0f)
		[
			Label(LOCTEXT("AfterBuying", "Just bought something? Once you have its role on our Discord, sign out and back in on the Yarin website, then press Refresh here: it unlocks."),
				Style.Body(9.0f), Style.BoneFaint, true)
		];
	}

	// Below the shop: what is sold on the website. These only open the browser; nothing is paid for from here.
	Page->AddSlot().AutoHeight().Padding(0.0f, 36.0f, 0.0f, 0.0f)
	[
		SectionHeader(LOCTEXT("YarinSection", "YARIN"), LOCTEXT("YarinText", "AI for your game project, in the Editor and on your desktop."))
	];
	Page->AddSlot().AutoHeight()
	[
		BuildStudioBanner(ContentWidth)
	];
	Page->AddSlot().AutoHeight().Padding(0.0f, Gap, 0.0f, 0.0f)
	[
		BuildPlans(ContentWidth)
	];

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			BuildTopBar()
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Rule(&Style.LineBrush)
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SAssignNew(Scroll, SScrollBox)
			+ SScrollBox::Slot().HAlign(HAlign_Center).Padding(PagePad, 24.0f, PagePad, 40.0f)
			[
				SNew(SBox).WidthOverride(ContentWidth)
				[
					Page
				]
			]
		];
}

TSharedRef<SWidget> SACFLauncherPanel::BuildTopBar()
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const TSharedPtr<FACFLauncherClient> Shared = Client;
	const TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);

	const FVector2D LogoSize(68.0, 26.0);
	if (const FSlateBrush* Logo = PictureBrush(FACFLauncherStyle::ResourceFile(TEXT("DarkTowerLogo.png")), TEXT("bar"), LogoSize, NoCorners))
	{
		Bar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 14.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(LogoSize.X).HeightOverride(LogoSize.Y)
			[
				SNew(SImage).Image(Logo)
			]
		];
	}
	Bar->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		Label(LOCTEXT("BarTitle", "LAUNCHER"), Style.Display(11.0f, 360), Style.GiltBright)
	];
	Bar->AddSlot().FillWidth(1.0f)
	[
		SNew(SSpacer)
	];

	// "Name (Plan)" as the sign-in saves it: the name plain, the plan in gilt.
	FString Name = Client->GetAccountLabel();
	FString Plan;
	int32 Open = INDEX_NONE;
	if (Name.EndsWith(TEXT(")")) && Name.FindLastChar(TEXT('('), Open) && Open > 0)
	{
		Plan = Name.Mid(Open + 1, Name.Len() - Open - 2).TrimStartAndEnd();
		Name = Name.Left(Open).TrimStartAndEnd();
	}
	if (!Name.IsEmpty())
	{
		const TSharedRef<SHorizontalBox> Chip = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Label(FText::FromString(Name), Style.Body(9.5f), Style.Bone)
			];
		if (!Plan.IsEmpty())
		{
			Chip->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
			[
				Label(FText::FromString(Plan), Style.BodyBold(9.5f), Style.GiltBright)
			];
		}
		Bar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
		[
			SNew(SBorder).BorderImage(&Style.ChipBrush).Padding(FMargin(13.0f, 5.0f))
			.ToolTipText(LOCTEXT("ChipTip", "The account this shop is open for."))
			[
				Chip
			]
		];
	}
	// The only documentation button of the launcher: one for everything in the shop, not one on each card.
	Bar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
	[
		ShopButton(Style.GhostButton, LOCTEXT("Docs", "Documentation"), Style.BoneSoft, LOCTEXT("DocsTip", "Open the documentation in your browser."),
			FOnClicked::CreateLambda([]() { FACFLauncherClient::OpenInBrowser(FACFLauncherClient::DocsPageUrl()); return FReply::Handled(); }))
	];
	Bar->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		ShopButton(Style.GhostButton, LOCTEXT("Refresh", "Refresh"), Style.BoneSoft, LOCTEXT("RefreshTip", "Check again what your account has and what is new."),
			FOnClicked::CreateLambda([Shared]() { Shared->Refresh(); return FReply::Handled(); }))
	];

	return SNew(SBorder).BorderImage(&Style.BarBrush).Padding(FMargin(PagePad, 10.0f))
		[
			Bar
		];
}

TSharedRef<SWidget> SACFLauncherPanel::BuildHero(const TSharedPtr<FACFLauncherItem>& Item, float Width)
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const float Height = FMath::Clamp(FMath::RoundToFloat(Width * 0.34f), 270.0f, 400.0f);
	const bool bNarrow = Width < 640.0f;
	const float SidePad = bNarrow ? 26.0f : 40.0f;
	const float TextWidth = bNarrow ? Width - 2.0f * SidePad : FMath::Min(Width * 0.5f, 540.0f);
	const FVector4 Corners(Radius, Radius, Radius, Radius);

	const TSharedRef<SHorizontalBox> Badges = SNew(SHorizontalBox);
	if (Item->bFeatured)
	{
		Badges->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
		[
			Badge(LOCTEXT("Featured", "FEATURED"), &Style.BadgeGiltBrush, Style.Ink)
		];
	}
	Badges->AddSlot().AutoWidth()
	[
		Item->bOwned
			? Badge(LOCTEXT("Yours", "YOURS"), &Style.BadgeGreenBrush, Style.Bone)
			: Badge(Item->IsSample() ? LOCTEXT("SampleBadge", "SAMPLE PROJECT") : LOCTEXT("ExtensionBadge", "EXTENSION"), &Style.BadgeDarkBrush, Style.BoneSoft)
	];

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[
			Badges
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)
		[
			Paragraph(FText::FromString(Item->Name.ToUpper()), Style.Display(bNarrow ? 19.0f : 26.0f, 40), Style.Bone, bNarrow ? 62.0f : 84.0f)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
		[
			Paragraph(FText::FromString(Item->Description), Style.Body(10.5f), Style.BoneSoft, 70.0f)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 18.0f, 0.0f, 0.0f)
		[
			BuildItemActions(Item, true)
		];
	if (!Item->bOwned && !Item->Requires.IsEmpty())
	{
		Column->AddSlot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)
		[
			Label(FText::Format(LOCTEXT("HeroUnlock", "Unlocks with {0}. Buy now opens the store in your browser."), FText::FromString(Item->Requires)),
				Style.Body(9.0f), Style.BoneMuted, true)
		];
	}

	const TSharedRef<SOverlay> Banner = SNew(SOverlay);
	if (const FSlateBrush* Picture = PictureBrush(Item->ImageFile, TEXT("banner"), FVector2D(Width, Height), Corners, FVector2D(0.5, 0.35)))
	{
		Banner->AddSlot()
		[
			SNew(SImage).Image(Picture)
		];
	}
	else
	{
		Banner->AddSlot()
		[
			SNew(SImage).Image(&Style.CardBrush)
		];
	}
	Banner->AddSlot()
	[
		SNew(SACFLauncherVeil).Color(Style.Page).Start(0.97f).Middle(bNarrow ? 0.86f : 0.74f).End(bNarrow ? 0.6f : 0.05f)
		.Corners(FVector4f(Radius, Radius, Radius, Radius))
	];
	Banner->AddSlot()
	[
		SNew(SImage).Image(&Style.BannerFrameBrush).Visibility(EVisibility::HitTestInvisible)
	];
	Banner->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(SidePad, 22.0f)
	[
		SNew(SBox).WidthOverride(TextWidth)
		[
			Column
		]
	];

	return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
		[
			Banner
		];
}

// Nothing is published for this account yet: the shop still opens as a shop, saying so, instead of an empty page.
TSharedRef<SWidget> SACFLauncherPanel::BuildEmptyShop(float Width)
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const float Height = FMath::Clamp(FMath::RoundToFloat(Width * 0.28f), 220.0f, 340.0f);
	const bool bNarrow = Width < 640.0f;
	const float SidePad = bNarrow ? 26.0f : 40.0f;
	const TSharedPtr<FACFLauncherClient> Shared = Client;

	const TSharedRef<SOverlay> Banner = SNew(SOverlay);
	if (const FSlateBrush* Picture = PictureBrush(FACFLauncherStyle::ResourceFile(TEXT("Welcome.jpg")), TEXT("banner"), FVector2D(Width, Height),
		FVector4(Radius, Radius, Radius, Radius), FVector2D(0.5, 0.3)))
	{
		Banner->AddSlot()
		[
			SNew(SImage).Image(Picture)
		];
	}
	else
	{
		Banner->AddSlot()
		[
			SNew(SImage).Image(&Style.CardBrush)
		];
	}
	Banner->AddSlot()
	[
		SNew(SACFLauncherVeil).Color(Style.Page).Start(0.97f).Middle(bNarrow ? 0.86f : 0.74f).End(bNarrow ? 0.6f : 0.05f)
		.Corners(FVector4f(Radius, Radius, Radius, Radius))
	];
	Banner->AddSlot()
	[
		SNew(SImage).Image(&Style.BannerFrameBrush).Visibility(EVisibility::HitTestInvisible)
	];
	Banner->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(SidePad, 22.0f)
	[
		SNew(SBox).WidthOverride(bNarrow ? Width - 2.0f * SidePad : FMath::Min(Width * 0.5f, 520.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
			[
				Badge(LOCTEXT("ComingSoon", "COMING SOON"), &Style.BadgeGiltBrush, Style.Ink)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)
			[
				Label(LOCTEXT("EmptyTitle", "THE SHELVES ARE BEING STOCKED"), Style.Display(bNarrow ? 17.0f : 22.0f, 40), Style.Bone, true)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				Label(LOCTEXT("EmptyText", "Sample projects and extensions will appear here as they are released, ready to install into this project with one button."),
					Style.Body(10.5f), Style.BoneSoft, true)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 18.0f, 0.0f, 0.0f)
			[
				ShopButton(Style.GhostButton, LOCTEXT("CheckAgain", "Check again"), Style.GiltBright, LOCTEXT("CheckAgainTip", "See if something new has been released."),
					FOnClicked::CreateLambda([Shared]() { Shared->Refresh(); return FReply::Handled(); }))
			]
		]
	];

	return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
		[
			Banner
		];
}

TSharedRef<SWidget> SACFLauncherPanel::BuildItemCard(const TSharedPtr<FACFLauncherItem>& Item, float Width)
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	// The card has a one-pixel frame; the picture sits inside it, 16:9.
	const float PictureWidth = Width - 2.0f;
	const float PictureHeight = FMath::RoundToFloat(PictureWidth * 9.0f / 16.0f);
	const FVector4 TopCorners(Radius - 1.0f, Radius - 1.0f, 0.0f, 0.0f);

	// What this project already has of the item, from the note the install leaves in its folders.
	const FString Installed = Item->bOwned ? ACFLauncherInstaller::InstalledVersion(Item->Id, Item->ContentFolders) : FString();
	const bool bUpdate = !Installed.IsEmpty() && !Installed.Equals(Item->Version, ESearchCase::CaseSensitive);

	const TSharedRef<SOverlay> Picture = SNew(SOverlay);
	// Until the picture arrives, or when it cannot be fetched, the card keeps an empty frame of the same size.
	if (const FSlateBrush* Brush = PictureBrush(Item->ImageFile, TEXT("card"), FVector2D(PictureWidth, PictureHeight), TopCorners))
	{
		Picture->AddSlot()
		[
			SNew(SImage).Image(Brush)
		];
	}
	else
	{
		Picture->AddSlot()
		[
			SNew(SImage).Image(&Style.PictureEmptyBrush)
		];
	}
	Picture->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(10.0f)
	[
		!Item->bOwned ? Badge(LOCTEXT("Locked", "LOCKED"), &Style.BadgeDarkBrush, Style.BoneSoft)
		: bUpdate ? Badge(LOCTEXT("UpdateBadge", "UPDATE AVAILABLE"), &Style.BadgeRustBrush, Style.Bone)
		: !Installed.IsEmpty() ? Badge(LOCTEXT("InstalledBadge", "INSTALLED"), &Style.BadgeGreenBrush, Style.Bone)
		: Badge(LOCTEXT("Yours", "YOURS"), &Style.BadgeGreenBrush, Style.Bone)
	];

	// "v 1.2 · UE 5.8 · 2.1 GB"; for an update, which version is here and which one is ready.
	const FString Dot = FString(TEXT("  ")) + FString::Chr(0x00B7) + TEXT("  ");
	FString Meta = bUpdate
		? FText::Format(LOCTEXT("MetaUpdate", "v {0} installed, v {1} ready"), FText::FromString(Installed), FText::FromString(Item->Version)).ToString()
		: FText::Format(LOCTEXT("MetaVersion", "v {0}"), FText::FromString(Item->Version)).ToString();
	if (!Item->EngineVersion.IsEmpty()) { Meta += Dot + FText::Format(LOCTEXT("MetaEngine", "UE {0}"), FText::FromString(Item->EngineVersion)).ToString(); }
	if (Item->SizeBytes > 0) { Meta += Dot + SizeText(Item->SizeBytes).ToString(); }
	Picture->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(8.0f)
	[
		SNew(SBorder).BorderImage(&Style.MetaBrush).Padding(FMargin(8.0f, 3.0f)).Visibility(EVisibility::HitTestInvisible)
		[
			Label(FText::FromString(Meta), Style.Body(8.0f), Style.BoneSoft)
		]
	];

	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Label(FText::FromString(Item->Name.ToUpper()), Style.Display(12.0f, 30), Style.Bone, true)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
		[
			Paragraph(FText::FromString(Item->Description), Style.Body(9.5f), Style.BoneMuted, 82.0f)
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SSpacer).Size(FVector2D(0.0, 14.0))
		];
	if (!Item->bOwned && !Item->Requires.IsEmpty())
	{
		// What it takes to have it: a gilt bar, then the words.
		Body->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
		[
			SNew(SBorder).BorderImage(&Style.UnlockBrush).Padding(0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(2.0f)
					[
						SNew(SImage).Image(&Style.GiltBrush)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 7.0f, 5.0f, 7.0f)
				[
					Label(LOCTEXT("ToUnlock", "To unlock:"), Style.Body(9.0f), Style.BoneMuted)
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0.0f, 7.0f, 10.0f, 7.0f)
				[
					Label(FText::FromString(Item->Requires), Style.BodyBold(9.0f), Style.GiltBright, true)
				]
			]
		];
	}
	Body->AddSlot().AutoHeight()
	[
		BuildItemActions(Item, false)
	];

	// The frame lights up under the pointer. The account's own items carry a gilt frame even at rest.
	const FSlateBrush* Rest = Item->bOwned ? &Style.CardOwnedBrush : &Style.CardBrush;
	const FSlateBrush* Hover = Item->bOwned ? &Style.CardOwnedHoverBrush : &Style.CardHoverBrush;
	TSharedPtr<SBorder> Frame;
	SAssignNew(Frame, SBorder)
		.BorderImage(Rest)
		.Padding(1.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(PictureHeight)
				[
					Picture
				]
			]
			+ SVerticalBox::Slot().FillHeight(1.0f).Padding(16.0f, 14.0f, 16.0f, 16.0f)
			[
				Body
			]
		];
	const TWeakPtr<SBorder> WeakFrame = Frame;
	Frame->SetBorderImage(TAttribute<const FSlateBrush*>::CreateLambda([WeakFrame, Rest, Hover]()
	{
		const TSharedPtr<SBorder> Live = WeakFrame.Pin();
		return Live.IsValid() && Live->IsHovered() ? Hover : Rest;
	}));

	return SNew(SBox).WidthOverride(Width)
		[
			Frame.ToSharedRef()
		];
}

TSharedRef<SWidget> SACFLauncherPanel::BuildItemActions(const TSharedPtr<FACFLauncherItem>& Item, bool bBanner)
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const FACFLauncherDownload& Download = Client->GetDownload();
	const bool bRunning = Download.State == EACFLauncherDownloadState::Running;
	const bool bMine = Download.ItemId == Item->Id;
	const TSharedPtr<FACFLauncherClient> Shared = Client;

	// Not the account's: the price, and the way to the store. Nothing is downloaded and nothing is paid for here.
	if (!Item->bOwned)
	{
		const FString BuyUrl = Item->BuyUrl;
		const TSharedRef<SWidget> Price = Label(FText::FromString(Item->Price), Style.Display(bBanner ? 21.0f : 15.0f), Style.GiltPale);
		const TSharedRef<SWidget> Buy = ShopButton(Style.PrimaryButton, LOCTEXT("BuyNow", "Buy now"), Style.Ink,
			LOCTEXT("BuyNowTip", "Opens the store page in your browser. Nothing is charged from the Editor."),
			FOnClicked::CreateLambda([BuyUrl]() { FACFLauncherClient::OpenInBrowser(BuyUrl); return FReply::Handled(); }), bBanner);
		if (bBanner)
		{
			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 18.0f, 0.0f)
				[
					Price
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Buy
				];
		}
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				Price
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Buy
			];
	}

	if (bRunning && bMine)
	{
		// The byte count moves many times a second, so these read it as they are drawn instead of laying the page out again.
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(6.0f)
				[
					SNew(SProgressBar).Style(&Style.Progress).Percent_Lambda([Shared]() -> TOptional<float>
					{
						const FACFLauncherDownload& Now = Shared->GetDownload();
						return Now.Total > 0 ? TOptional<float>(static_cast<float>(static_cast<double>(Now.Received) / static_cast<double>(Now.Total))) : TOptional<float>();
					})
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Style.Body(9.0f)).ColorAndOpacity(FSlateColor(Style.BoneSoft)).Text_Lambda([Shared]()
					{
						const FACFLauncherDownload& Now = Shared->GetDownload();
						if (Now.Total > 0 && Now.Received >= Now.Total) { return LOCTEXT("Installing", "Installing..."); }
						return Now.Total > 0
							? FText::Format(LOCTEXT("Progress", "Downloading {0} of {1}"), SizeText(Now.Received), SizeText(Now.Total))
							: FText::Format(LOCTEXT("ProgressOpen", "Downloading {0}"), SizeText(Now.Received));
					})
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)
				[
					ShopButton(Style.GhostButton, LOCTEXT("CancelDownload", "Cancel"), Style.BoneSoft, LOCTEXT("CancelDownloadTip", "Stop the download."),
						FOnClicked::CreateLambda([Shared]() { Shared->CancelDownload(); return FReply::Handled(); }))
				]
			];
	}

	// The account's own: install it, or bring the copy in this project up to date.
	const FString Installed = ACFLauncherInstaller::InstalledVersion(Item->Id, Item->ContentFolders);
	const bool bUpToDate = !Installed.IsEmpty() && Installed.Equals(Item->Version, ESearchCase::CaseSensitive);
	const bool bUpdate = !Installed.IsEmpty() && !bUpToDate;
	const TSharedRef<SButton> Action = ShopButton(
		bUpToDate ? Style.GhostButton : Style.OwnedButton,
		Installed.IsEmpty() ? LOCTEXT("Install", "Install") : bUpToDate ? LOCTEXT("Reinstall", "Reinstall") : LOCTEXT("Update", "Update"),
		bUpToDate ? Style.BoneSoft : Style.Bone,
		bRunning ? LOCTEXT("InstallBusyTip", "Another install is running. Wait for it to finish or cancel it.")
			: LOCTEXT("InstallTip", "Download this and install it into this project's Content folder. You are asked before anything starts."),
		FOnClicked::CreateSP(this, &SACFLauncherPanel::OnInstallClicked, Item), bBanner);
	Action->SetEnabled(!bRunning);

	const FText State = bUpdate ? FText::Format(LOCTEXT("StateUpdate", "Version {0} is ready"), FText::FromString(Item->Version))
		: bUpToDate ? LOCTEXT("StateInstalled", "Installed in this project")
		: LOCTEXT("StateIncluded", "Included with your account");
	const TSharedRef<SWidget> StateLabel = Label(State, Style.Body(9.0f), bUpdate ? Style.GiltBright : Style.GreenBright, true);

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	if (bBanner)
	{
		Box->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 16.0f, 0.0f)
			[
				Action
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				StateLabel
			]
		];
	}
	else
	{
		Box->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 10.0f, 0.0f)
			[
				StateLabel
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				Action
			]
		];
	}
	// How the last install of this item ended, until the next one starts.
	if (bMine && !Download.Message.IsEmpty())
	{
		Box->AddSlot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
		[
			Label(FText::FromString(Download.Message), Style.Body(9.0f),
				Download.State == EACFLauncherDownloadState::Done ? Style.GreenBright : Style.Rust, true)
		];
	}
	return Box;
}

FReply SACFLauncherPanel::OnInstallClicked(TSharedPtr<FACFLauncherItem> Item)
{
	AskAndInstall(Item);
	return FReply::Handled();
}

// ----------------------------------------------------------------------------------------------------------------------- Yarin

TSharedRef<SWidget> SACFLauncherPanel::BuildStudioBanner(float Width)
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const bool bNarrow = Width < 720.0f;
	const float Height = bNarrow ? 0.0f : FMath::Clamp(FMath::RoundToFloat(Width * 0.25f), 230.0f, 300.0f);
	const float PictureWidth = bNarrow ? 0.0f : FMath::RoundToFloat(Width * 0.58f) - 1.0f;
	const float TextWidth = bNarrow ? Width - 56.0f : FMath::Min(Width * 0.36f, 400.0f);

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	const FVector2D LogoSize(186.0, 50.0);
	if (const FSlateBrush* Logo = PictureBrush(FACFLauncherStyle::ResourceFile(TEXT("YarinStudioLogo.png")), TEXT("studio"), LogoSize, NoCorners))
	{
		Column->AddSlot().AutoHeight().HAlign(HAlign_Left)
		[
			SNew(SBox).WidthOverride(LogoSize.X).HeightOverride(LogoSize.Y)
			[
				SNew(SImage).Image(Logo)
			]
		];
	}
	else
	{
		Column->AddSlot().AutoHeight()
		[
			Label(LOCTEXT("StudioTitle", "YARIN STUDIO"), Style.Display(17.0f, 80), Style.Bone)
		];
	}
	Column->AddSlot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 0.0f)
	[
		Label(LOCTEXT("StudioText", "A desktop app with a team of AI agents for planning, design, code and art, working on your game project."),
			Style.Body(10.5f), Style.BoneSoft, true)
	];
	Column->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 18.0f, 0.0f, 0.0f)
	[
		ShopButton(Style.PrimaryButton, LOCTEXT("StudioButton", "Get Yarin Studio"), Style.Ink, LOCTEXT("StudioTip", "Opens the Yarin Studio page in your browser."),
			FOnClicked::CreateLambda([]() { FACFLauncherClient::OpenInBrowser(FACFLauncherClient::StudioPageUrl()); return FReply::Handled(); }), true)
	];

	const TSharedRef<SOverlay> Banner = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(&Style.CardBrush)
		];
	if (!bNarrow)
	{
		// The app itself, on the right, fading into the card on its left edge.
		if (const FSlateBrush* Picture = PictureBrush(FACFLauncherStyle::ResourceFile(TEXT("YarinStudio.jpg")), TEXT("studio"),
			FVector2D(PictureWidth, Height - 2.0f), FVector4(0.0, Radius - 1.0, Radius - 1.0, 0.0), FVector2D(0.0, 0.0)))
		{
			Banner->AddSlot().HAlign(HAlign_Right).Padding(1.0f)
			[
				SNew(SBox).WidthOverride(PictureWidth).HeightOverride(Height - 2.0f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SImage).Image(Picture)
					]
					+ SOverlay::Slot()
					[
						SNew(SACFLauncherVeil).Color(Style.Card).Start(1.0f).Middle(0.12f).End(0.0f)
					]
				]
			];
		}
	}
	Banner->AddSlot()
	[
		SNew(SImage).Image(&Style.BannerFrameBrush).Visibility(EVisibility::HitTestInvisible)
	];
	Banner->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(bNarrow ? FMargin(28.0f, 26.0f) : FMargin(36.0f, 20.0f))
	[
		SNew(SBox).WidthOverride(TextWidth)
		[
			Column
		]
	];

	if (bNarrow)
	{
		return SNew(SBox).WidthOverride(Width)
			[
				Banner
			];
	}
	return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
		[
			Banner
		];
}

TSharedRef<SWidget> SACFLauncherPanel::BuildPlans(float Width)
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const TArray<FACFLauncherPlan>& Plans = Client->GetPlans();
	const auto OpenPlans = []() { FACFLauncherClient::OpenInBrowser(FACFLauncherClient::PlansPageUrl()); return FReply::Handled(); };

	// No plans from the cloud: one card that leads to the plans page.
	if (Plans.IsEmpty())
	{
		return SNew(SBorder).BorderImage(&Style.CardBrush).Padding(FMargin(24.0f, 20.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						Label(LOCTEXT("PlansTitle", "YARIN PLANS"), Style.Display(12.0f, 60), Style.Bone)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
					[
						Label(LOCTEXT("PlansText", "Compare the Yarin plans and subscribe, or change your plan, on the Dark Tower website."), Style.Body(9.5f), Style.BoneMuted, true)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.0f, 0.0f, 0.0f, 0.0f)
				[
					ShopButton(Style.PrimaryButton, LOCTEXT("PlansButton", "See the plans"), Style.Ink, LOCTEXT("PlansTip", "Opens the plans page in your browser."),
						FOnClicked::CreateLambda(OpenPlans))
				]
			];
	}

	bool bAnyCurrent = false;
	double CurrentPrice = 0.0;
	for (const FACFLauncherPlan& Plan : Plans)
	{
		if (Plan.bCurrent) { bAnyCurrent = true; CurrentPrice = Plan.PriceUsdMonthly; }
	}
	const int32 Columns = FMath::Clamp(FMath::FloorToInt32((Width + Gap) / (MinPlanWidth + Gap)), 1, Plans.Num());
	const float CardWidth = FMath::FloorToFloat((Width - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns));

	const TSharedRef<SVerticalBox> Grid = SNew(SVerticalBox);
	for (int32 Start = 0; Start < Plans.Num(); Start += Columns)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 Index = Start; Index < FMath::Min(Start + Columns, Plans.Num()); ++Index)
		{
			Row->AddSlot().AutoWidth().Padding(Index == Start ? 0.0f : Gap, 0.0f, 0.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(CardWidth)
				[
					BuildPlanCard(Plans[Index], bAnyCurrent, CurrentPrice, Plans.Num() == 1)
				]
			];
		}
		Grid->AddSlot().AutoHeight().Padding(0.0f, Start == 0 ? 0.0f : Gap, 0.0f, 0.0f)
		[
			Row
		];
	}
	Grid->AddSlot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 0.0f)
	[
		Label(LOCTEXT("PlansNote", "Plans are bought and changed on the Dark Tower website. Nothing is charged from the Editor."), Style.Body(9.0f), Style.BoneFaint, true)
	];
	return Grid;
}

TSharedRef<SWidget> SACFLauncherPanel::BuildPlanCard(const FACFLauncherPlan& Plan, bool bAnyCurrent, double CurrentPrice, bool bOnlyPlan)
{
	const FACFLauncherStyle& Style = FACFLauncherStyle::Get();
	const auto OpenPlans = []() { FACFLauncherClient::OpenInBrowser(FACFLauncherClient::PlansPageUrl()); return FReply::Handled(); };
	const FText Tip = LOCTEXT("PlanTip", "Opens the plans page in your browser.");

	const TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			Label(FText::FromString(Plan.Name.ToUpper()), Style.Display(12.5f, 60), Style.Bone, true)
		];
	if (Plan.bCurrent)
	{
		Head->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			Badge(LOCTEXT("YourPlan", "YOUR PLAN"), &Style.BadgeGreenBrush, Style.Bone)
		];
	}
	else if (!Plan.Badge.IsEmpty())
	{
		Head->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			Badge(FText::FromString(Plan.Badge.ToUpper()), &Style.BadgeGiltBrush, Style.Ink)
		];
	}

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Head
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
			[
				Label(FText::FromString(FString::Printf(TEXT("$ %.2f"), Plan.PriceUsdMonthly)), Style.Display(20.0f), Style.GiltPale)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(8.0f, 0.0f, 0.0f, 5.0f)
			[
				Label(LOCTEXT("PerMonth", "/ month"), Style.Body(9.5f), Style.BoneFaint)
			]
		];
	if (Plan.MonthlyCredits > 0)
	{
		Column->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
		[
			Label(FText::Format(LOCTEXT("Credits", "{0} credits every month"), FText::AsNumber(Plan.MonthlyCredits)), Style.BodyBold(9.5f), Style.BoneSoft, true)
		];
	}
	if (!Plan.Tagline.IsEmpty())
	{
		Column->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
		[
			Label(FText::FromString(Plan.Tagline), Style.Body(9.5f), Style.BoneMuted, true)
		];
	}
	for (int32 Index = 0; Index < Plan.Features.Num(); ++Index)
	{
		Column->AddSlot().AutoHeight().Padding(0.0f, Index == 0 ? 14.0f : 7.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 5.0f, 10.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(6.0f).HeightOverride(6.0f)
				[
					SNew(SImage).Image(&Style.DotBrush)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				Label(FText::FromString(Plan.Features[Index]), Style.Body(9.5f), Style.BoneSoft, true)
			]
		];
	}
	Column->AddSlot().FillHeight(1.0f)
	[
		SNew(SSpacer).Size(FVector2D(0.0, 18.0))
	];

	// One button, always to the plans page: what it says depends on where the account stands.
	const bool bUpgrade = bAnyCurrent && !Plan.bCurrent && Plan.PriceUsdMonthly > CurrentPrice;
	const bool bPrimary = bUpgrade || (!bAnyCurrent && (bOnlyPlan || !Plan.Badge.IsEmpty()));
	Column->AddSlot().AutoHeight().HAlign(HAlign_Fill)
	[
		ShopButton(bPrimary ? Style.PrimaryButton : Style.GhostButton,
			Plan.bCurrent ? LOCTEXT("ManagePlan", "Manage on the website") : bUpgrade ? LOCTEXT("UpgradePlan", "Upgrade")
				: bAnyCurrent ? LOCTEXT("SwitchPlan", "Switch plan") : LOCTEXT("ChoosePlan", "Choose this plan"),
			bPrimary ? Style.Ink : Plan.bCurrent ? Style.BoneMuted : Style.GiltBright,
			Tip, FOnClicked::CreateLambda(OpenPlans))
	];

	return SNew(SBorder).BorderImage(Plan.bCurrent ? &Style.CardOwnedBrush : &Style.CardBrush).Padding(FMargin(22.0f, 20.0f, 22.0f, 22.0f))
		[
			Column
		];
}

// -------------------------------------------------------------------------------------------------------------------- pictures

const FSlateBrush* SACFLauncherPanel::PictureBrush(const FString& File, const TCHAR* Slot, FVector2D DrawSize, const FVector4& Corners, FVector2D Anchor)
{
	if (File.IsEmpty() || DrawSize.X <= 0.0 || DrawSize.Y <= 0.0 || !FSlateApplication::IsInitialized()) { return nullptr; }

	// The first time a file is asked for it is read from the disk, which also says how large it is.
	FIntPoint Pixels(0, 0);
	if (const FIntPoint* Known = PictureSizes.Find(File)) { Pixels = *Known; }
	else
	{
		if (FPaths::FileExists(File)) { Pixels = FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(FName(*File)); }
		PictureSizes.Add(File, Pixels);
	}
	if (Pixels.X <= 0 || Pixels.Y <= 0) { return nullptr; }

	TSharedPtr<FSlateDynamicImageBrush>& Brush = Pictures.FindOrAdd(File + TEXT("|") + Slot);
	if (!Brush.IsValid()) { Brush = MakeShared<FSlateDynamicImageBrush>(FName(*File), DrawSize); }
	Brush->SetImageSize(FVector2f(DrawSize));

	// Fill the box without stretching: the part of the picture that does not fit is cut off, around the anchor.
	const double PictureAspect = static_cast<double>(Pixels.X) / static_cast<double>(Pixels.Y);
	const double BoxAspect = DrawSize.X / DrawSize.Y;
	FVector2f Shown(1.0f, 1.0f);
	if (PictureAspect > BoxAspect) { Shown.X = static_cast<float>(BoxAspect / PictureAspect); }
	else { Shown.Y = static_cast<float>(PictureAspect / BoxAspect); }
	const FVector2f From((1.0f - Shown.X) * static_cast<float>(FMath::Clamp(Anchor.X, 0.0, 1.0)), (1.0f - Shown.Y) * static_cast<float>(FMath::Clamp(Anchor.Y, 0.0, 1.0)));
	Brush->SetUVRegion(FBox2f(From, From + Shown));

	const bool bRounded = Corners.X > 0.0 || Corners.Y > 0.0 || Corners.Z > 0.0 || Corners.W > 0.0;
	Brush->DrawAs = bRounded ? ESlateBrushDrawType::RoundedBox : ESlateBrushDrawType::Image;
	Brush->OutlineSettings = FSlateBrushOutlineSettings(Corners, FSlateColor(FLinearColor::Transparent), 0.0f);
	return Brush.Get();
}

// --------------------------------------------------------------------------------------------------------------------- install

// It can be several GB and it changes the open project: the person is told where it goes, what it takes and what it
// replaces, and confirms each of those before anything is fetched.
void SACFLauncherPanel::AskAndInstall(const TSharedPtr<FACFLauncherItem>& Item)
{
	if (!Item.IsValid() || !Item->bOwned || Item->ContentFolders.IsEmpty()) { return; }
	const FText Name = FText::FromString(Item->Name);
	const auto FolderLines = [](const TArray<FString>& Folders)
	{
		FString Lines;
		for (const FString& Folder : Folders) { Lines += FString::Printf(TEXT("\n    Content/%s"), *Folder); }
		return FText::FromString(Lines);
	};

	// The archive and what comes out of it sit on the project's disk together until the install ends. A replaced folder
	// is only freed after the new one is in place, so its size is not counted as room.
	const bool bFetched = FACFLauncherClient::IsDownloaded(*Item);
	const int64 NeededBytes = (bFetched ? 0 : FMath::Max<int64>(Item->SizeBytes, 0)) + FMath::Max<int64>(Item->InstallBytes, 0);
	const FText Needed = SizeText(NeededBytes);
	const FString ContentDir = ACFLauncherInstaller::ProjectContentDir();
	const FText Where = FText::FromString(ContentDir);
	uint64 DiskTotal = 0;
	uint64 DiskFree = 0;
	const bool bFreeKnown = FPlatformMisc::GetDiskTotalAndFreeSpace(ContentDir, DiskTotal, DiskFree);
	if (bFreeKnown && DiskFree < static_cast<uint64>(NeededBytes) + FreeSpaceMargin)
	{
		FMessageDialog::Open(EAppMsgCategory::Error, EAppMsgType::Ok, FText::Format(
			LOCTEXT("NoSpace", "There is not enough free space to install {0}.\n\nIt needs up to {1} while it installs, and the disk of this project has {2} free:\n{3}\n\nFree up some space on that disk and try again."),
			Name, Needed, SizeText(static_cast<int64>(DiskFree)), Where), LOCTEXT("NoSpaceTitle", "Not enough free space"));
		return;
	}

	const FText Question = FText::Format(
		LOCTEXT("ConfirmInstall", "{0} will be installed into this project:\n{1}\n\nIt adds these folders:{2}\n\nDownload: {3}\nSpace needed while it installs: up to {4}\nFree space on that disk: {5}\n\nDepending on your connection this can take a long time. Keep the Editor open until it finishes; while the files are unpacked the Editor shows a progress window and cannot be used.\n\nStart?"),
		Name, Where, FolderLines(Item->ContentFolders),
		bFetched ? LOCTEXT("AlreadyFetched", "already done") : SizeText(Item->SizeBytes),
		Needed, bFreeKnown ? SizeText(static_cast<int64>(DiskFree)) : LOCTEXT("FreeUnknown", "could not be checked"));
	if (FMessageDialog::Open(EAppMsgCategory::Info, EAppMsgType::YesNo, Question, FText::Format(LOCTEXT("ConfirmInstallTitle", "Install {0}"), Name)) != EAppReturnType::Yes) { return; }

	// An update or a reinstall deletes what is there. Asked on its own, so it cannot be agreed to by skimming the first window.
	const TArray<FString> Existing = ACFLauncherInstaller::ExistingFolders(Item->ContentFolders);
	if (Existing.Num() > 0)
	{
		const FText Warning = FText::Format(
			LOCTEXT("ConfirmReplace", "These folders are already in this project and will be DELETED and replaced with version {0} of {1}:{2}\n\nAnything you changed or added inside them will be lost. If you want to keep it, answer No and copy those folders somewhere else first.\n\nDelete them and install the new version?"),
			FText::FromString(Item->Version), Name, FolderLines(Existing));
		if (FMessageDialog::Open(EAppMsgCategory::Warning, EAppMsgType::YesNo, Warning, LOCTEXT("ConfirmReplaceTitle", "Replace existing folders?")) != EAppReturnType::Yes) { return; }
	}

	// Only a sample can bring project settings, and taking them is the person's choice.
	bool bInstallConfig = false;
	if (Item->bHasConfig && Item->IsSample())
	{
		const FText Settings = FText::Format(
			LOCTEXT("ConfirmSettings", "{0} also comes with project settings (input, collision, gameplay tags and similar) that it needs to work as shown.\n\nYes: install the content and the settings. Settings files of this project with the same name are replaced; a copy of each is kept in the project's Saved folder. The Editor must be restarted afterwards.\n\nNo: install the content only and leave this project's settings as they are.\n\nCancel: do not install."),
			Name);
		const EAppReturnType::Type Answer = FMessageDialog::Open(EAppMsgCategory::Warning, EAppMsgType::YesNoCancel, Settings, LOCTEXT("ConfirmSettingsTitle", "Install the project settings too?"));
		if (Answer != EAppReturnType::Yes && Answer != EAppReturnType::No) { return; }
		bInstallConfig = Answer == EAppReturnType::Yes;
	}

	Client->StartInstall(Item->Id, bInstallConfig);
}

#undef LOCTEXT_NAMESPACE
