#include "DNUpdatePopup.h"
#include "EditorStyleSet.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/SRichTextBlock.h"
#include "Widgets/Input/SCheckBox.h"
#include "Interfaces/IPluginManager.h"
#include "Lib/UserConfig.h"

void DNUpdatePopup::OnBrowserLinkClicked(const FSlateHyperlinkRun::FMetadata& Metadata)
{
	const FString* URL = Metadata.Find(TEXT("href"));

	if (URL)
	{
		FPlatformProcess::LaunchURL(**URL, nullptr, nullptr);
	}
}

static const TCHAR* PopupConfigSection = TEXT("DarkerNodes.UpdatePopup");
static const TCHAR* LastShownVersionKey = TEXT("LastShownVersion");
static const TCHAR* NeverShowAgainKey = TEXT("NeverShowAgain");

void DNUpdatePopup::OnNeverShowAgainChanged(ECheckBoxState NewState)
{
	GConfig->SetBool(PopupConfigSection, NeverShowAgainKey, NewState == ECheckBoxState::Checked, DNUserConfig::GetFilePath());
	GConfig->Flush(false, DNUserConfig::GetFilePath());
}

FString DNUpdatePopup::GetPluginVersion()
{
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("DarkerNodes"));
	return Plugin.IsValid() ? Plugin->GetDescriptor().VersionName : FString();
}

void DNUpdatePopup::Register()
{
	bool bNeverShowAgain = false;
	GConfig->GetBool(PopupConfigSection, NeverShowAgainKey, bNeverShowAgain, DNUserConfig::GetFilePath());
	if (bNeverShowAgain)
	{
		return;
	}

	const FString CurrentPluginVersion = GetPluginVersion();
	FString LastShownVersion;
	GConfig->GetString(PopupConfigSection, LastShownVersionKey, LastShownVersion, DNUserConfig::GetFilePath());

	if (LastShownVersion == CurrentPluginVersion)
	{
		return;
	}

	GConfig->SetString(PopupConfigSection, LastShownVersionKey, *CurrentPluginVersion, DNUserConfig::GetFilePath());
	GConfig->Flush(false, DNUserConfig::GetFilePath());

	FCoreDelegates::GetOnPostEngineInit().AddLambda([]()
	{
		Open();
	});
}

void DNUpdatePopup::Open()
{
	if (!FSlateApplication::Get().CanDisplayWindows())
	{
		return;
	}

	TSharedRef<SBorder> WindowContent = SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("ToolPanel.GroupBorder"))
			.Padding(FMargin(8.0f, 8.0f));

	TSharedPtr<SWindow> Window = SNew(SWindow)
				.AutoCenter(EAutoCenter::PreferredWorkArea)
				.SupportsMaximize(false)
				.SupportsMinimize(false)
				.SizingRule(ESizingRule::FixedSize)
				.ClientSize(FVector2D(600, 400))
				.Title(FText::FromString("Darker Nodes"))
				.IsTopmostWindow(true)
	[
		WindowContent
	];

	const FSlateFontInfo HeadingFont = FCoreStyle::GetDefaultFontStyle("Regular", 24);
	const FSlateFontInfo ContentFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);

	TSharedRef<SVerticalBox> InnerContent = SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		  .AutoHeight()
		  .Padding(10)
		[
			SNew(STextBlock)
			.Font(HeadingFont)
			.Text(FText::FromString(FString::Printf(TEXT("Darker Nodes v%s"), *GetPluginVersion())))
		]
		+ SVerticalBox::Slot()
		  .FillHeight(1.0)
		  .Padding(10)
		[
			SNew(SBorder)
			.Padding(10)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.DarkGroupBorder"))
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SNew(SRichTextBlock)
					.Text(FText::FromString(R"(
<LargeText>Hello and thank you for using Darker Nodes!</>

First thing first, if you've been enjoying using it, it would mean a lot if you could just drop <a id="browser" href="https://www.fab.com/listings/7fcc3b88-bddc-4ac7-8132-1be496bb3caf">a small review on the marketplace page</> :). I also wanted to mention that I made another plugin to update the Blueprint wires style called <a id="browser" href="https://www.fab.com/listings/d6148766-27b1-47db-a730-832c53b7a895">Electronic Nodes</>.

But let's keep it short, here are the cool new features (and bugfixes) of version 3.8!


<LargeText>Version 3.8</>

<RichTextBlock.Bold>Features</>

* Choose where the theme colors are applied: editor and Blueprint, Blueprint only, or disabled
* Add a "Selection Outline Thickness" option to make selected nodes easier to spot (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/190">issue #190</>)
* Add a "Never show this again" option to this popup

<RichTextBlock.Bold>Bugfixes</>

* Fix this popup showing on every launch and global settings not saving when the plugin folder is read-only (Fab install, source control). Both are now stored in your user folder and shared across engine versions
* Fix settings and presets being reset on launch with global settings (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/189">issue #189</>)
* Fix node body not matching the node size, "Extend Nodes" is now enabled by default (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/198">issue #198</>)
* Fix unreadable comment bubbles (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/180">issue #180</>)
* Fix theme materials being saved on launch, which asked for a source control checkout (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/182">issue #182</>)
* Ask for a restart when changing "Activate Blueprint Theme" or "Var Node Line" (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/191">issue #191</>)
* Fix bold texts using the regular font
* Fix Balsamiq Sans bold font replacing the regular one
* Fix theme materials not being refreshed after a plugin update
* Fix "Blueprint validators may be missing" warnings on startup
* Remove the Niagara plugin dependency
* Clean up the module on shutdown


<LargeText>Version 3.7</>

<RichTextBlock.Bold>Features</>

* Add color theme toggle (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/183">issue #183</>)


<LargeText>Version 3.6</>

<RichTextBlock.Bold>Bugfixes</>

* Fix Popup appearing on each start (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/194">issue #194</>)


<LargeText>Version 3.5</>

<RichTextBlock.Bold>Bugfixes</>

* Fix 5.4 compilation (<a id="browser" href="https://github.com/hugoattal/DarkerNodes/issues/187">issue #187</>)


<a id="browser" href="https://github.com/hugoattal/DarkerNodes#changelog">See complete changelog</>
)"))
					.TextStyle(FAppStyle::Get(), "NormalText")
					.DecoratorStyleSet(&FAppStyle::Get())
					.AutoWrapText(true)
					+ SRichTextBlock::HyperlinkDecorator(TEXT("browser"), FSlateHyperlinkRun::FOnClick::CreateStatic(&OnBrowserLinkClicked))
				]
			]
		]
		+ SVerticalBox::Slot()
		  .AutoHeight()
		  .Padding(10, 0)
		[
			SNew(SCheckBox)
			.IsChecked(ECheckBoxState::Unchecked)
			.OnCheckStateChanged_Static(&OnNeverShowAgainChanged)
			[
				SNew(STextBlock)
				.Text(FText::FromString("Never show this again"))
			]
		]
		+ SVerticalBox::Slot()
		  .AutoHeight()
		  .Padding(10)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SButton)
				.Text(FText::FromString("Leave a review <3"))
				.HAlign(HAlign_Center)
				.OnClicked_Lambda([]()
				{
					const FString URL = "https://www.fab.com/listings/7fcc3b88-bddc-4ac7-8132-1be496bb3caf";
					FPlatformProcess::LaunchURL(*URL, nullptr, nullptr);

					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SSpacer)
				.Size(FVector2D(20, 10))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SButton)
				.Text(FText::FromString("Discover Electronic Nodes"))
				.HAlign(HAlign_Center)
				.OnClicked_Lambda([]()
				{
					const FString URL = "https://www.fab.com/listings/d6148766-27b1-47db-a730-832c53b7a895";
					FPlatformProcess::LaunchURL(*URL, nullptr, nullptr);

					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SSpacer)
				.Size(FVector2D(20, 10))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SButton)
				.Text(FText::FromString("Close this window"))
				.HAlign(HAlign_Center)
				.OnClicked_Lambda([Window]()
				{
					Window->RequestDestroyWindow();

					return FReply::Handled();
				})
			]
		];

	WindowContent->SetContent(InnerContent);
	Window = FSlateApplication::Get().AddWindow(Window.ToSharedRef());
}
