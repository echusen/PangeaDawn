// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "Containers/Ticker.h"
#include "Modules/ModuleManager.h"

class FACFLauncherClient;

/**
 * The Dark Tower Launcher tab: after sign-in it lists the sample projects and extensions the account may download,
 * and links to Yarin Studio and the Yarin subscriptions on the website.
 */
class FAscentLauncherModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
	void OpenLauncherTab();
	TSharedRef<class SDockTab> SpawnLauncherTab(const class FSpawnTabArgs& Args);

	// Once, a little after the Editor opens: reads the shop with the saved sign-in and tells the person when something
	// installed in this project has a new version, or when the account has something new. Says nothing when signed out.
	bool CheckForNews(float DeltaTime);
	void AnnounceNews();

	// One client for the Editor session, so a download keeps going while the tab is closed.
	TSharedPtr<FACFLauncherClient> Client;
	FTSTicker::FDelegateHandle NewsTicker;
	FDelegateHandle NewsListener;

	// The launcher's icon for the toolbar button, the menu entry and the tab; menus look icons up by style set name.
	TSharedPtr<class FSlateStyleSet> Icons;
};
