// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Interfaces/IHttpRequest.h"
#include "ACFLauncherInstaller.h"

enum class EACFLauncherState : uint8
{
	SignedOut,
	SigningIn,
	Loading,
	Ready,
	Failed
};

/** One sample project or extension in the shop: one this account has and can install, or one it can buy. */
struct FACFLauncherItem
{
	FString Id;
	FString Kind;
	FString Name;
	FString Description;
	FString Version;
	FString EngineVersion;
	FString DownloadPath;
	FString ImagePath;
	/** The download. */
	int64 SizeBytes = 0;
	/** What it takes in the project once unpacked. */
	int64 InstallBytes = 0;
	/** The folders it puts in the project's Content. A folder of the same name already there is replaced. */
	TArray<FString> ContentFolders;
	/** A sample that also brings project settings; the person chooses whether to take them. */
	bool bHasConfig = false;
	/** The picture on this computer once it has been fetched; empty until then. */
	FString ImageFile;
	/** The account has it and can install it. Otherwise the card is locked and leads to the store. */
	bool bOwned = false;
	/** The shop card of an item that is for sale, as the cloud wrote it: the price as text, the store page (https only) and what unlocks it. */
	FString Price;
	FString BuyUrl;
	FString Requires;
	/** The item shown in the large banner on top. */
	bool bFeatured = false;

	bool IsSample() const { return Kind == TEXT("sample"); }
};

/** One Yarin plan as the website shows it. The launcher only links to the website for it. */
struct FACFLauncherPlan
{
	FString Name;
	double PriceUsdMonthly = 0.0;
	int64 MonthlyCredits = 0;
	FString Tagline;
	TArray<FString> Features;
	/** A short label the cloud puts on a plan ("Most popular"); empty for none. */
	FString Badge;
	/** The plan of the signed-in account. */
	bool bCurrent = false;
};

enum class EACFLauncherDownloadState : uint8
{
	None,
	Running,
	Done,
	Failed
};

/** The one download-and-install in progress, or the last one that ended. Done means installed. */
struct FACFLauncherDownload
{
	EACFLauncherDownloadState State = EACFLauncherDownloadState::None;
	FString ItemId;
	/** Where the archive waits between download and install. It is deleted once installed. */
	FString File;
	int64 Received = 0;
	int64 Total = 0;
	FString Message;
};

/**
 * Talks to the Yarin cloud for the launcher: sign-in, the shop (what this account has and what it can buy), the plans, pictures
 * and downloads. Nothing is listed or fetched before sign-in. What the account has is decided by the cloud from its Discord roles;
 * buying happens on the store page in the browser, never here.
 */
class FACFLauncherClient : public TSharedFromThis<FACFLauncherClient>
{
public:
	~FACFLauncherClient();

	/** Reads the saved sign-in and loads the list; asks for a sign-in when there is none. */
	void Refresh();
	void SignIn();
	void CancelSignIn();
	/** Downloads the item into the open project and installs it there. One at a time. */
	void StartInstall(const FString& ItemId, bool bInstallConfig);
	void CancelDownload();
	/** The archive is already in the project from an install that did not finish, so it is not fetched again. */
	static bool IsDownloaded(const FACFLauncherItem& Item);

	EACFLauncherState GetState() const { return State; }
	/** What the person reads while there is no list: why, and what to press. */
	const FString& GetStatusText() const { return StatusText; }
	const FString& GetAccountLabel() const { return AccountLabel; }
	const TArray<TSharedPtr<FACFLauncherItem>>& GetItems() const { return Items; }
	/** Empty when the cloud sent none: the panel then shows its link to the plans page instead of the cards. */
	const TArray<FACFLauncherPlan>& GetPlans() const { return Plans; }
	const FACFLauncherDownload& GetDownload() const { return Download; }
	/** Opens a store or website page in the person's browser. Only https pages are opened. */
	static void OpenInBrowser(const FString& Url);

	/** The name the item's file gets on this computer; empty when the cloud sent nothing usable. */
	static FString FileNameOf(const FACFLauncherItem& Item);
	static FString StudioPageUrl();
	static FString PlansPageUrl();
	/** The one documentation page the launcher links to, for every sample and extension. */
	static FString DocsPageUrl();

	/** State, list, a picture or the download changed. */
	FSimpleMulticastDelegate Changed;

private:
	void Enter(EACFLauncherState NewState, const FString& NewStatusText);
	void Http(const TCHAR* Verb, const FString& Url, const FString& BearerToken, const FString& Body, TFunction<void(int32, const FString&)> Done);
	void LoadCatalog();
	void FetchImage(const TSharedPtr<FACFLauncherItem>& Item);
	void StopSignIn();
	bool PollSignIn(float DeltaTime);
	void FinishDownload(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded);
	void FailDownload(const FString& Why);
	void QueueInstall();
	bool RunInstall(float DeltaTime);

	EACFLauncherState State = EACFLauncherState::SignedOut;
	FString StatusText;
	FString Token;
	FString AccountLabel;
	TArray<TSharedPtr<FACFLauncherItem>> Items;
	TArray<FACFLauncherPlan> Plans;
	/** Picture address on the cloud -> the copy on this computer, so a refresh does not fetch it again. */
	TMap<FString, FString> ImageFiles;
	/** Bumped whenever earlier answers stop being wanted (refresh, sign-in, cancel). */
	int32 Generation = 0;

	FString SignInCode;
	double SignInDeadline = 0.0;
	bool bPollInFlight = false;
	FTSTicker::FDelegateHandle PollTicker;

	FACFLauncherDownload Download;
	FHttpRequestPtr DownloadRequest;
	TSharedPtr<FArchive> DownloadStream;
	FString DownloadPartFile;
	bool bDownloadCancelled = false;
	/** What to unpack once the download is whole. */
	FACFLauncherInstallRequest PendingInstall;
	FTSTicker::FDelegateHandle InstallTicker;
	bool bInstalling = false;
};
