// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "AscentLauncher.h"
#include "ACFLauncherClient.h"
#include "ACFLauncherInstaller.h"
#include "ACFLauncherStyle.h"
#include "SACFLauncherPanel.h"
#include "Brushes/SlateImageBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreMisc.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Styling/SlateStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#define LOCTEXT_NAMESPACE "FAscentLauncherModule"

static const FName AscentLauncherTabName(TEXT("AscentLauncher"));
static const FName AscentLauncherIconsName(TEXT("AscentLauncherIcons"));
static const FName AscentLauncherIconName(TEXT("AscentLauncher.Icon"));
static const TCHAR* NewsConfigSection = TEXT("AscentLauncher");
// Long enough for the Editor to finish opening the project before anything is fetched or shown.
static const float NewsCheckDelaySeconds = 20.0f;
// The launcher is not ready yet: keep its toolbar button hidden. The Tools menu entry and the tab still work.
static constexpr bool bShowLauncherToolbarButton = false;

void FAscentLauncherModule::StartupModule()
{
	Icons = MakeShared<FSlateStyleSet>(AscentLauncherIconsName);
	const FString IconFile = FACFLauncherStyle::ResourceFile(TEXT("LauncherIcon.png"));
	Icons->Set(AscentLauncherIconName, new FSlateImageBrush(IconFile, FVector2D(20.0, 20.0)));
	Icons->Set("AscentLauncher.Icon.Small", new FSlateImageBrush(IconFile, FVector2D(16.0, 16.0)));
	FSlateStyleRegistry::RegisterSlateStyle(*Icons);

	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		AscentLauncherTabName,
		FOnSpawnTab::CreateRaw(this, &FAscentLauncherModule::SpawnLauncherTab))
		.SetDisplayName(LOCTEXT("TabTitle", "Dark Tower Launcher"))
		.SetTooltipText(LOCTEXT("TabTooltip", "Sample projects and extensions for your account, Yarin Studio and Yarin subscriptions"))
		.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory())
		.SetIcon(FSlateIcon(AscentLauncherIconsName, AscentLauncherIconName));

	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FAscentLauncherModule::RegisterMenus));

	// Not in a commandlet or an automated run: there is nobody to tell.
	if (!IsRunningCommandlet() && !FApp::IsUnattended() && FSlateApplication::IsInitialized())
	{
		NewsTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FAscentLauncherModule::CheckForNews), NewsCheckDelaySeconds);
	}
}

void FAscentLauncherModule::ShutdownModule()
{
	FTSTicker::GetCoreTicker().RemoveTicker(NewsTicker);
	if (Client.IsValid()) { Client->Changed.Remove(NewsListener); }
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(AscentLauncherTabName);
	Client.Reset();
	if (Icons.IsValid())
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*Icons);
		Icons.Reset();
	}
}

void FAscentLauncherModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	if (UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools"))
	{
		FToolMenuSection& Section = Menu->FindOrAddSection("Yarin");
		Section.Label = LOCTEXT("YarinSection", "Yarin");
		Section.AddMenuEntry(
			"AscentLauncher",
			LOCTEXT("OpenLauncher", "Dark Tower Launcher"),
			LOCTEXT("OpenLauncherTooltip", "Sample projects and extensions for your account, Yarin Studio and Yarin subscriptions"),
			FSlateIcon(AscentLauncherIconsName, AscentLauncherIconName),
			FUIAction(FExecuteAction::CreateRaw(this, &FAscentLauncherModule::OpenLauncherTab)));
	}

	// A button on the main toolbar, in the same section and style as the Yarin button: icon and name, one click to the shop.
	if (!bShowLauncherToolbarButton) { return; }
	if (UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar"))
	{
		FToolMenuSection& Section = Toolbar->FindOrAddSection("ACF");
		FToolMenuEntry& Entry = Section.AddEntry(FToolMenuEntry::InitToolBarButton(
			"AscentLauncherToolbar",
			FUIAction(FExecuteAction::CreateRaw(this, &FAscentLauncherModule::OpenLauncherTab)),
			LOCTEXT("ToolbarLabel", "Launcher"),
			LOCTEXT("ToolbarTooltip", "Dark Tower Launcher: sample projects and extensions to install into this project, Yarin Studio and the Yarin plans"),
			FSlateIcon(AscentLauncherIconsName, AscentLauncherIconName)));
		Entry.StyleNameOverride = "CalloutToolbar";
	}
}

bool FAscentLauncherModule::CheckForNews(float DeltaTime)
{
	// The launcher tab may be open already (the Editor reopens it with the layout): it has its own list, or is fetching it.
	const bool bTabOpenedFirst = Client.IsValid();
	if (!bTabOpenedFirst) { Client = MakeShared<FACFLauncherClient>(); }
	NewsListener = Client->Changed.AddRaw(this, &FAscentLauncherModule::AnnounceNews);
	if (bTabOpenedFirst)
	{
		AnnounceNews();
	}
	else
	{
		// With no saved sign-in this asks nothing and opens nothing: the launcher simply stays signed out.
		Client->Refresh();
	}
	return false;
}

void FAscentLauncherModule::AnnounceNews()
{
	if (!Client.IsValid() || Client->GetState() == EACFLauncherState::Loading) { return; }
	// One answer is enough, whatever it is: signed out or unreachable means there is nothing to say.
	Client->Changed.Remove(NewsListener);
	NewsListener.Reset();
	if (Client->GetState() != EACFLauncherState::Ready) { return; }

	// What was already told, as "item=version", kept with the project so each piece of news is told once.
	TArray<FString> Told;
	GConfig->GetArray(NewsConfigSection, TEXT("Told"), Told, GEditorPerProjectIni);
	bool bCheckedBefore = false;
	GConfig->GetBool(NewsConfigSection, TEXT("Checked"), bCheckedBefore, GEditorPerProjectIni);

	TArray<FString> Updates;
	TArray<FString> Arrivals;
	TArray<FString> NowTold;
	for (const TSharedPtr<FACFLauncherItem>& Item : Client->GetItems())
	{
		if (!Item->bOwned) { continue; }
		const FString Key = Item->Id + TEXT("=") + Item->Version;
		NowTold.Add(Key);
		if (Told.Contains(Key)) { continue; }
		const FString Installed = ACFLauncherInstaller::InstalledVersion(Item->Id, Item->ContentFolders);
		if (!Installed.IsEmpty())
		{
			if (!Installed.Equals(Item->Version, ESearchCase::CaseSensitive)) { Updates.Add(Item->Name); }
		}
		// The first look only takes note of what the account has: everything would be "new" otherwise.
		else if (bCheckedBefore && !Told.ContainsByPredicate([&Item](const FString& Entry) { return Entry.StartsWith(Item->Id + TEXT("=")); }))
		{
			Arrivals.Add(Item->Name);
		}
	}
	GConfig->SetArray(NewsConfigSection, TEXT("Told"), NowTold, GEditorPerProjectIni);
	GConfig->SetBool(NewsConfigSection, TEXT("Checked"), true, GEditorPerProjectIni);
	GConfig->Flush(false, GEditorPerProjectIni);
	if (Updates.IsEmpty() && Arrivals.IsEmpty()) { return; }

	TArray<FString> Lines;
	if (!Updates.IsEmpty())
	{
		Lines.Add(FText::Format(LOCTEXT("NewsUpdates", "A new version is available for: {0}"), FText::FromString(FString::Join(Updates, TEXT(", ")))).ToString());
	}
	if (!Arrivals.IsEmpty())
	{
		Lines.Add(FText::Format(LOCTEXT("NewsArrivals", "New for your account: {0}"), FText::FromString(FString::Join(Arrivals, TEXT(", ")))).ToString());
	}
	FNotificationInfo Info(LOCTEXT("NewsTitle", "Dark Tower Launcher"));
	Info.SubText = FText::FromString(FString::Join(Lines, TEXT("\n")));
	Info.Hyperlink = FSimpleDelegate::CreateRaw(this, &FAscentLauncherModule::OpenLauncherTab);
	Info.HyperlinkText = LOCTEXT("NewsOpen", "Open the launcher");
	Info.Image = Icons.IsValid() ? Icons->GetBrush(AscentLauncherIconName) : nullptr;
	Info.ExpireDuration = 15.0f;
	Info.bUseLargeFont = false;
	FSlateNotificationManager::Get().AddNotification(Info);
}

void FAscentLauncherModule::OpenLauncherTab()
{
	FGlobalTabmanager::Get()->TryInvokeTab(AscentLauncherTabName);
}

TSharedRef<SDockTab> FAscentLauncherModule::SpawnLauncherTab(const FSpawnTabArgs& Args)
{
	if (!Client.IsValid()) { Client = MakeShared<FACFLauncherClient>(); }
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SACFLauncherPanel, Client.ToSharedRef())
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FAscentLauncherModule, AscentLauncher)
