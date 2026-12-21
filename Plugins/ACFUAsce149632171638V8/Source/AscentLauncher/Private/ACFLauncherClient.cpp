// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFLauncherClient.h"
#include "ACFAssistantSettings.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Editor.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/WindowsHWrapper.h"
#include <wincrypt.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
	using FObject = TSharedPtr<FJsonObject>;

	const TCHAR* DefaultCloudUrl = TEXT("https://yarin.darktowerinteractive.com");
	const TCHAR* WebsiteUrl = TEXT("https://darktowerinteractive.com");
	// Every picture and download the cloud lists lives under this path; anything else in an answer is ignored.
	const TCHAR* FilesPrefix = TEXT("/launcher-files/");
	const int32 MaxImageBytes = 8 * 1024 * 1024;

	FObject Parse(const FString& Text)
	{
		FObject Result;
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Result);
		return Result;
	}

	FString Field(const FObject& Json, const TCHAR* Key)
	{
		FString Text;
		if (Json) { Json->TryGetStringField(Key, Text); }
		return Text;
	}

	FObject Child(const FObject& Json, const TCHAR* Key)
	{
		const FObject* Result = nullptr;
		return Json && Json->TryGetObjectField(Key, Result) ? *Result : FObject();
	}

	FString Encode(const FObject& Json)
	{
		FString Text;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
		FJsonSerializer::Serialize(Json.ToSharedRef(), Writer);
		return Text;
	}

	bool IsSecureOrLoopbackUrl(const FString& Url)
	{
		if (Url.StartsWith(TEXT("https://"))) { return true; }
		// A prefix test alone would trust "http://localhost.evil.example": the host must end right after the loopback name.
		for (const FStringView Loopback : {TEXTVIEW("http://127.0.0.1"), TEXTVIEW("http://localhost")})
		{
			if (!Url.StartsWith(Loopback)) { continue; }
			const TCHAR Next = Url.Len() > Loopback.Len() ? Url[Loopback.Len()] : TEXT('\0');
			if (Next == TEXT('\0') || Next == TEXT(':') || Next == TEXT('/')) { return true; }
		}
		return false;
	}

	// The same cloud the Yarin sign-in uses, so the saved sign-in is only ever sent where it was issued.
	FString CloudUrl()
	{
		FString Url = UACFAssistantSettings::Get().YarinCloudUrl.TrimStartAndEnd();
		while (Url.EndsWith(TEXT("/"))) { Url.LeftChopInline(1); }
		return IsSecureOrLoopbackUrl(Url) ? Url : FString(DefaultCloudUrl);
	}

	// ---------------------------------------------------------------------------------------------------------- saved sign-in
	// The launcher and the Yarin panel are one account on one device. The Yarin panel (AscentACFAssistant) keeps that sign-in in a
	// file sealed for this Windows user, and does not expose it to other modules, so the launcher reads and writes the same file in
	// the same format and asks the cloud for a sign-in under the same device name. A second, separate sign-in would use up one more
	// of the account's device slots and sign the Yarin panel out. When this module moves next to the assistant's source, replace
	// this block with a call into it.

	struct FSavedSignIn
	{
		FString Token;
		FString AccountLabel;
	};

	FString SavedSignInPath()
	{
		return FPaths::Combine(FPlatformProcess::UserSettingsDir(), TEXT("ACFAssistant/yarin_session.dat"));
	}

	FString DeviceFingerprint()
	{
		return FMD5::HashAnsiString(*FString::Printf(TEXT("ue-native|%s|%s"), FPlatformProcess::ComputerName(), FPlatformProcess::UserName()));
	}

	bool ProtectSecret(const FString& Plain, TArray<uint8>& OutProtected)
	{
		OutProtected.Reset();
#if PLATFORM_WINDOWS
		const FTCHARToUTF8 Utf8(*Plain);

		DATA_BLOB In;
		In.cbData = static_cast<DWORD>(Utf8.Length());
		In.pbData = reinterpret_cast<BYTE*>(const_cast<ANSICHAR*>(Utf8.Get()));
		DATA_BLOB Out = {};
		if (!::CryptProtectData(&In, L"Yarin", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &Out)) { return false; }
		OutProtected.Append(Out.pbData, static_cast<int32>(Out.cbData));
		::LocalFree(Out.pbData);
		return true;
#else
		return false;
#endif
	}

	bool UnprotectSecret(const TArray<uint8>& Protected, FString& OutPlain)
	{
		OutPlain.Reset();
#if PLATFORM_WINDOWS
		if (Protected.IsEmpty()) { return false; }
		DATA_BLOB In;
		In.cbData = static_cast<DWORD>(Protected.Num());
		In.pbData = const_cast<BYTE*>(Protected.GetData());
		DATA_BLOB Out = {};
		if (!::CryptUnprotectData(&In, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &Out)) { return false; }
		const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Out.pbData), static_cast<int32>(Out.cbData));
		OutPlain = FString(Converted.Length(), Converted.Get());
		::LocalFree(Out.pbData);
		return true;
#else
		return false;
#endif
	}

	FSavedSignIn ReadSavedSignIn()
	{
		FSavedSignIn Saved;
		const FString Path = SavedSignInPath();
		TArray<uint8> Bytes;
		FString Text;
		// Not signed in is the normal first-run state, so a missing file must not reach LoadFileToArray, which logs a warning for it.
		const int64 StoredSize = IFileManager::Get().FileSize(*Path);
		if (StoredSize <= 0 || StoredSize > 64 * 1024 || !FFileHelper::LoadFileToArray(Bytes, *Path) || !UnprotectSecret(Bytes, Text))
		{
			return Saved;
		}
		const FObject Json = Parse(Text);
		Saved.Token = Field(Json, TEXT("deviceToken"));
		Saved.AccountLabel = Field(Json, TEXT("accountLabel"));
		return Saved;
	}

	void WriteSavedSignIn(const FString& Token, const FString& AccountLabel)
	{
		// The gateway fields belong to the Yarin panel and to the account that was signed in before: left empty, the panel asks for
		// fresh ones with this sign-in the next time it connects.
		FObject Json = MakeShared<FJsonObject>();
		Json->SetStringField(TEXT("deviceToken"), Token);
		Json->SetStringField(TEXT("gatewayKey"), FString());
		Json->SetStringField(TEXT("gatewayBaseUrl"), FString());
		Json->SetStringField(TEXT("accountLabel"), AccountLabel);
		TArray<uint8> Protected;
		// Not saved means the sign-in is asked for again next session; this session keeps working.
		if (!ProtectSecret(Encode(Json), Protected)) { return; }
		const FString Path = SavedSignInPath();
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		FFileHelper::SaveArrayToFile(Protected, *Path);
	}

	// The same label the Yarin panel saves, so the shared file reads the same whichever of the two wrote it.
	FString AccountLabelFrom(const FObject& Account)
	{
		FString Name = Field(Account, TEXT("displayName"));
		if (Name.IsEmpty()) { Name = Field(Account, TEXT("username")); }
		if (Name.IsEmpty()) { Name = Field(Account, TEXT("discordUsername")); }
		if (Name.IsEmpty()) { Name = Field(Account, TEXT("email")); }
		FString Plan = Field(Account, TEXT("tierDisplayName"));
		if (Plan.IsEmpty()) { Plan = Field(Account, TEXT("tierName")); }
		if (Name.IsEmpty()) { return Plan; }
		return Plan.IsEmpty() ? Name : Name + TEXT(" (") + Plan + TEXT(")");
	}
}

FString FACFLauncherClient::StudioPageUrl()
{
	return FString(WebsiteUrl) + TEXT("/yarin-studio");
}

FString FACFLauncherClient::DocsPageUrl()
{
	// The same page the ACF plugin gives as its documentation.
	return TEXT("https://slimwiki.com/dark-tower-int/acfu/welcome");
}

FString FACFLauncherClient::PlansPageUrl()
{
	return FString(WebsiteUrl) + TEXT("/plans");
}

void FACFLauncherClient::OpenInBrowser(const FString& Url)
{
	// A buy link comes from the cloud and is handed to Windows to open: only a plain https address gets that far.
	if (!Url.StartsWith(TEXT("https://")) || Url.Len() > 512) { return; }
	for (const TCHAR Character : Url)
	{
		if (Character <= TEXT(' ') || Character == TEXT('"') || Character == TEXT('\'') || Character == TEXT('`') || Character > 126) { return; }
	}
	FPlatformProcess::LaunchURL(*Url, nullptr, nullptr);
}

FString FACFLauncherClient::FileNameOf(const FACFLauncherItem& Item)
{
	// The name comes from the cloud: only its last part is used, and anything Windows cannot have in a file name is replaced.
	const FString Name = FPaths::MakeValidFileName(FPaths::GetCleanFilename(FGenericPlatformHttp::UrlDecode(Item.DownloadPath)), TEXT('_'));
	return Name == TEXT(".") || Name == TEXT("..") ? FString() : Name;
}

FACFLauncherClient::~FACFLauncherClient()
{
	FTSTicker::GetCoreTicker().RemoveTicker(PollTicker);
	FTSTicker::GetCoreTicker().RemoveTicker(InstallTicker);
	// The request keeps its own hold on the file being written and closes it once it has stopped.
	if (DownloadRequest.IsValid()) { DownloadRequest->CancelRequest(); }
}

void FACFLauncherClient::Enter(EACFLauncherState NewState, const FString& NewStatusText)
{
	State = NewState;
	StatusText = NewStatusText;
	Changed.Broadcast();
}

void FACFLauncherClient::Http(const TCHAR* Verb, const FString& Url, const FString& BearerToken, const FString& Body,
	TFunction<void(int32, const FString&)> Done)
{
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(Verb);
	Request->SetTimeout(30.0f);
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	if (!BearerToken.IsEmpty()) { Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + BearerToken); }
	if (!Body.IsEmpty())
	{
		Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Request->SetContentAsString(Body);
	}
	TWeakPtr<FACFLauncherClient> WeakSelf = AsShared();
	Request->OnProcessRequestComplete().BindLambda([WeakSelf, Sent = Generation, Done = MoveTemp(Done)](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		const TSharedPtr<FACFLauncherClient> Self = WeakSelf.Pin();
		// A refresh, cancel or newer attempt bumped the generation: this answer belongs to something the person already left.
		if (!Self.IsValid() || Self->Generation != Sent) { return; }
		Done(bConnected && Response.IsValid() ? Response->GetResponseCode() : 0, Response.IsValid() ? Response->GetContentAsString() : FString());
	});
	Request->ProcessRequest();
}

// ------------------------------------------------------------------------------------------------------------------------ list

void FACFLauncherClient::Refresh()
{
	StopSignIn();
	const FSavedSignIn Saved = ReadSavedSignIn();
	Token = Saved.Token;
	AccountLabel = Saved.AccountLabel;
	if (Token.IsEmpty())
	{
		Items.Reset();
		Plans.Reset();
		Enter(EACFLauncherState::SignedOut, TEXT("Sign in with your Yarin account to see the sample projects and extensions available to you."));
		return;
	}
	LoadCatalog();
}

void FACFLauncherClient::LoadCatalog()
{
	Items.Reset();
	Plans.Reset();
	Enter(EACFLauncherState::Loading, TEXT("Opening the shop..."));
	// The shop keeps one build of an item for each Unreal version, and files saved by one do not open in an older
	// one: saying which Unreal this is gets the build made for it.
	const FEngineVersion& Engine = FEngineVersion::Current();
	const FString Catalog = FString::Printf(TEXT("%s/api/launcher/catalog?engine=%d.%d"), *CloudUrl(), Engine.GetMajor(), Engine.GetMinor());
	Http(TEXT("GET"), Catalog, Token, FString(), [this](int32 Status, const FString& Text)
	{
		if (Status == 401 || Status == 403)
		{
			Token.Reset();
			Enter(EACFLauncherState::SignedOut, TEXT("Your sign-in expired or was removed. Press Sign in."));
			return;
		}
		const FObject Json = Status == 200 ? Parse(Text) : FObject();
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Json.IsValid() || !Json->TryGetArrayField(TEXT("items"), Values))
		{
			Enter(EACFLauncherState::Failed, Status == 0
				? TEXT("The launcher could not reach the Yarin cloud. Check your connection and press Try again.")
				: TEXT("The launcher is not available right now. Press Try again in a moment."));
			return;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const FObject Entry = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject();
			if (!Entry.IsValid()) { continue; }
			const TSharedPtr<FACFLauncherItem> Item = MakeShared<FACFLauncherItem>();
			Item->Id = Field(Entry, TEXT("id"));
			Item->Kind = Field(Entry, TEXT("kind"));
			Item->Name = Field(Entry, TEXT("name"));
			Item->Description = Field(Entry, TEXT("description"));
			Item->Version = Field(Entry, TEXT("version"));
			Item->EngineVersion = Field(Entry, TEXT("engineVersion"));
			Item->DownloadPath = Field(Entry, TEXT("downloadPath"));
			Item->ImagePath = Field(Entry, TEXT("imagePath"));
			double Size = 0.0;
			Entry->TryGetNumberField(TEXT("sizeBytes"), Size);
			Item->SizeBytes = static_cast<int64>(Size);
			double Installed = 0.0;
			Entry->TryGetNumberField(TEXT("installBytes"), Installed);
			Item->InstallBytes = static_cast<int64>(Installed);
			Entry->TryGetBoolField(TEXT("hasConfig"), Item->bHasConfig);
			// The folder names end up in paths that are created and deleted in the project, so one that is not a plain name
			// drops the whole item instead of being trusted.
			const TArray<TSharedPtr<FJsonValue>>* Folders = nullptr;
			bool bFoldersUsable = Entry->TryGetArrayField(TEXT("contentFolders"), Folders) && Folders->Num() > 0;
			for (int32 Index = 0; bFoldersUsable && Index < Folders->Num(); ++Index)
			{
				FString Folder;
				bFoldersUsable = (*Folders)[Index].IsValid() && (*Folders)[Index]->TryGetString(Folder) && ACFLauncherInstaller::IsContentFolderName(Folder);
				Item->ContentFolders.Add(Folder);
			}
			if (!bFoldersUsable) { continue; }
			if (Item->Id.IsEmpty() || Item->Name.IsEmpty()) { continue; }

			// The account has the item when the cloud says so and gives its download. Anything else is a shop card: it needs a
			// store page to lead to, and one that is not a plain https address is not kept.
			bool bOwnedByCloud = true;
			Entry->TryGetBoolField(TEXT("owned"), bOwnedByCloud);
			Item->bOwned = bOwnedByCloud && Item->DownloadPath.StartsWith(FilesPrefix);
			if (!Item->bOwned) { Item->DownloadPath.Reset(); }
			Item->Price = Field(Entry, TEXT("price")).TrimStartAndEnd();
			Item->BuyUrl = Field(Entry, TEXT("buyUrl"));
			Item->Requires = Field(Entry, TEXT("requires")).TrimStartAndEnd();
			if (!Item->BuyUrl.StartsWith(TEXT("https://"))) { Item->BuyUrl.Reset(); }
			Entry->TryGetBoolField(TEXT("featured"), Item->bFeatured);
			if (!Item->bOwned && Item->BuyUrl.IsEmpty()) { continue; }

			if (!Item->ImagePath.StartsWith(FilesPrefix)) { Item->ImagePath.Reset(); }
			if (const FString* Known = ImageFiles.Find(Item->ImagePath)) { Item->ImageFile = *Known; }
			Items.Add(Item);
		}

		// The plans are an extra under the shop: none, or one that cannot be read, only means the panel links to the plans page.
		const TArray<TSharedPtr<FJsonValue>>* PlanValues = nullptr;
		if (Json->TryGetArrayField(TEXT("plans"), PlanValues))
		{
			for (const TSharedPtr<FJsonValue>& Value : *PlanValues)
			{
				const FObject Entry = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject();
				if (!Entry.IsValid()) { continue; }
				FACFLauncherPlan Plan;
				Plan.Name = Field(Entry, TEXT("displayName")).TrimStartAndEnd();
				if (Plan.Name.IsEmpty() || !Entry->TryGetNumberField(TEXT("priceUsdMonthly"), Plan.PriceUsdMonthly) || Plan.PriceUsdMonthly < 0.0) { continue; }
				double Credits = 0.0;
				Entry->TryGetNumberField(TEXT("monthlyCredits"), Credits);
				Plan.MonthlyCredits = static_cast<int64>(FMath::Max(Credits, 0.0));
				Plan.Tagline = Field(Entry, TEXT("tagline")).TrimStartAndEnd();
				Plan.Badge = Field(Entry, TEXT("badge")).TrimStartAndEnd();
				Entry->TryGetBoolField(TEXT("isCurrent"), Plan.bCurrent);
				const TArray<TSharedPtr<FJsonValue>>* Features = nullptr;
				if (Entry->TryGetArrayField(TEXT("features"), Features))
				{
					for (const TSharedPtr<FJsonValue>& Feature : *Features)
					{
						FString Line;
						if (Feature.IsValid() && Feature->TryGetString(Line) && !Line.TrimStartAndEnd().IsEmpty()) { Plan.Features.Add(Line.TrimStartAndEnd()); }
					}
				}
				Plans.Add(MoveTemp(Plan));
			}
		}
		Enter(EACFLauncherState::Ready, FString());
		for (const TSharedPtr<FACFLauncherItem>& Item : Items)
		{
			if (!Item->ImagePath.IsEmpty() && Item->ImageFile.IsEmpty()) { FetchImage(Item); }
		}
	});
}

void FACFLauncherClient::FetchImage(const TSharedPtr<FACFLauncherItem>& Item)
{
	const FString ImagePath = Item->ImagePath;
	const FString Extension = FPaths::GetExtension(ImagePath).ToLower();
	if (Extension != TEXT("png") && Extension != TEXT("jpg") && Extension != TEXT("jpeg")) { return; }

	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(CloudUrl() + ImagePath);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(60.0f);
	Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Token);
	TWeakPtr<FACFLauncherClient> WeakSelf = AsShared();
	TWeakPtr<FACFLauncherItem> WeakItem = Item;
	Request->OnProcessRequestComplete().BindLambda([WeakSelf, WeakItem, Sent = Generation, ImagePath, Extension](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		const TSharedPtr<FACFLauncherClient> Self = WeakSelf.Pin();
		if (!Self.IsValid() || Self->Generation != Sent) { return; }
		// A picture that does not arrive leaves the card without one; the item itself is unaffected.
		if (!bConnected || !Response.IsValid() || Response->GetResponseCode() != 200) { return; }
		const TArray<uint8>& Bytes = Response->GetContent();
		if (Bytes.IsEmpty() || Bytes.Num() > MaxImageBytes) { return; }
		// Named after its content: Slate keeps a picture under its file name, so a changed picture must get a new name to be drawn.
		const FString File = FPaths::Combine(FPlatformProcess::UserTempDir(), TEXT("YarinLauncher"),
			FMD5::HashBytes(Bytes.GetData(), Bytes.Num()) + TEXT(".") + Extension);
		if (!FPaths::FileExists(File) && !FFileHelper::SaveArrayToFile(Bytes, *File)) { return; }
		Self->ImageFiles.Add(ImagePath, File);
		if (const TSharedPtr<FACFLauncherItem> Live = WeakItem.Pin()) { Live->ImageFile = File; }
		Self->Changed.Broadcast();
	});
	Request->ProcessRequest();
}

// --------------------------------------------------------------------------------------------------------------------- sign-in

void FACFLauncherClient::SignIn()
{
	StopSignIn();
	Items.Reset();
	Plans.Reset();
	Enter(EACFLauncherState::SigningIn, TEXT("Opening the sign-in page..."));

	FObject Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("fingerprint"), DeviceFingerprint());
	Body->SetStringField(TEXT("deviceName"), TEXT("Yarin (Unreal Editor)"));
	Body->SetStringField(TEXT("platform"), TEXT("win32"));
	Body->SetStringField(TEXT("ueVersion"), FEngineVersion::Current().ToString(EVersionComponent::Patch));
	if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT(UE_PLUGIN_NAME)))
	{
		Body->SetStringField(TEXT("pluginVersion"), Plugin->GetDescriptor().VersionName);
	}
	const FString Cloud = CloudUrl();
	Http(TEXT("POST"), Cloud + TEXT("/api/device-auth"), FString(), Encode(Body), [this, Cloud](int32 Status, const FString& Text)
	{
		if (State != EACFLauncherState::SigningIn) { return; }
		const FObject Json = Parse(Text);
		const FString Code = Field(Json, TEXT("code"));
		const FString Url = Field(Json, TEXT("verificationUrl"));
		// The sign-in page is only ever opened on the cloud that issued the code.
		if (Status != 200 || Code.IsEmpty() || !Url.StartsWith(Cloud + TEXT("/auth/device?")))
		{
			Enter(EACFLauncherState::SignedOut,
				Status == 0 ? TEXT("The launcher could not reach the Yarin cloud. Check your connection and try again.")
				: Status == 429 ? TEXT("Too many sign-in attempts. Wait a minute and try again.")
				: TEXT("The sign-in could not start. Try again."));
			return;
		}
		SignInCode = Code;
		double Interval = 5.0;
		Json->TryGetNumberField(TEXT("interval"), Interval);
		const float PollInterval = static_cast<float>(FMath::Clamp(Interval, 3.0, 15.0));
		// The code is good for 10 minutes; the cloud's own expiry wins when it sends one.
		SignInDeadline = FPlatformTime::Seconds() + 10.0 * 60.0;
		FDateTime Expires;
		if (FDateTime::ParseIso8601(*Field(Json, TEXT("expiresAt")), Expires))
		{
			const double Remaining = (Expires - FDateTime::UtcNow()).GetTotalSeconds();
			if (Remaining > 0.0 && Remaining < 30.0 * 60.0) { SignInDeadline = FPlatformTime::Seconds() + Remaining; }
		}
		FPlatformProcess::LaunchURL(*Url, nullptr, nullptr);
		PollTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FACFLauncherClient::PollSignIn), PollInterval);
		Enter(EACFLauncherState::SigningIn, FString::Printf(TEXT("Finish signing in in your browser (code %s). The launcher continues on its own."), *Code));
	});
}

void FACFLauncherClient::CancelSignIn()
{
	if (State != EACFLauncherState::SigningIn) { return; }
	StopSignIn();
	Enter(EACFLauncherState::SignedOut, TEXT("Sign in with your Yarin account to see the sample projects and extensions available to you."));
}

void FACFLauncherClient::StopSignIn()
{
	FTSTicker::GetCoreTicker().RemoveTicker(PollTicker);
	PollTicker.Reset();
	SignInCode.Reset();
	bPollInFlight = false;
	// Any request still in flight belongs to what just ended.
	++Generation;
}

bool FACFLauncherClient::PollSignIn(float)
{
	if (State != EACFLauncherState::SigningIn || SignInCode.IsEmpty())
	{
		PollTicker.Reset();
		return false;
	}
	if (FPlatformTime::Seconds() > SignInDeadline)
	{
		StopSignIn();
		Enter(EACFLauncherState::SignedOut, TEXT("The sign-in timed out. Press Sign in to try again."));
		return false;
	}
	if (bPollInFlight) { return true; }
	bPollInFlight = true;
	const FString Url = CloudUrl() + TEXT("/api/device-auth-token?code=") + FGenericPlatformHttp::UrlEncode(SignInCode);
	Http(TEXT("GET"), Url, FString(), FString(), [this](int32 Status, const FString& Text)
	{
		bPollInFlight = false;
		if (State != EACFLauncherState::SigningIn) { return; }
		// 202 is "still waiting". A network error or a busy cloud is also just a missed poll: the code stays valid, so the next one asks again.
		if (Status == 404 || Status == 410 || Status == 409)
		{
			StopSignIn();
			Enter(EACFLauncherState::SignedOut, Status == 410 ? TEXT("The sign-in expired. Press Sign in to try again.")
				: TEXT("That sign-in was already used or is no longer valid. Press Sign in to try again."));
			return;
		}
		if (Status != 200) { return; }
		const FObject Json = Parse(Text);
		const FString NewToken = Field(Json, TEXT("deviceToken"));
		if (Field(Json, TEXT("status")) != TEXT("authorized") || NewToken.IsEmpty()) { return; }
		const FString Label = AccountLabelFrom(Child(Json, TEXT("account")));
		StopSignIn();
		Token = NewToken;
		AccountLabel = Label;
		WriteSavedSignIn(Token, AccountLabel);
		LoadCatalog();
	});
	return true;
}

// --------------------------------------------------------------------------------------------------------- download and install

bool FACFLauncherClient::IsDownloaded(const FACFLauncherItem& Item)
{
	const FString FileName = FileNameOf(Item);
	return !FileName.IsEmpty() && Item.SizeBytes > 0 && IFileManager::Get().FileSize(*(ACFLauncherInstaller::DownloadsDir() / FileName)) == Item.SizeBytes;
}

void FACFLauncherClient::StartInstall(const FString& ItemId, bool bInstallConfig)
{
	if (Download.State == EACFLauncherDownloadState::Running) { return; }
	const TSharedPtr<FACFLauncherItem>* Found = Items.FindByPredicate([&ItemId](const TSharedPtr<FACFLauncherItem>& Item) { return Item->Id == ItemId; });
	// A locked item has no download: its card leads to the store instead.
	if (!Found || !(*Found)->bOwned) { return; }
	const TSharedPtr<FACFLauncherItem> Item = *Found;

	Download = FACFLauncherDownload();
	DownloadPartFile.Reset();
	Download.ItemId = ItemId;
	Download.Total = Item->SizeBytes;
	bDownloadCancelled = false;

	const FString FileName = FileNameOf(*Item);
	if (FileName.IsEmpty() || Item->ContentFolders.IsEmpty())
	{
		FailDownload(TEXT("This item cannot be installed right now. Press Refresh and try again."));
		return;
	}
	// The archive waits inside the project, on the project's disk, and is deleted once installed.
	const FString Folder = ACFLauncherInstaller::DownloadsDir();
	Download.File = FPaths::Combine(Folder, FileName);
	PendingInstall = FACFLauncherInstallRequest();
	PendingInstall.ZipFile = Download.File;
	PendingInstall.ItemId = Item->Id;
	PendingInstall.ItemName = Item->Name;
	PendingInstall.Version = Item->Version;
	PendingInstall.ContentFolders = Item->ContentFolders;
	// Project settings only ever come with a sample, and only when the person said yes.
	PendingInstall.bInstallConfig = bInstallConfig && Item->bHasConfig && Item->IsSample();

	if (IsDownloaded(*Item))
	{
		// Left by an install that was cancelled or postponed: the same file, so it is not fetched twice.
		Download.Received = Download.Total;
		Download.State = EACFLauncherDownloadState::Running;
		Changed.Broadcast();
		QueueInstall();
		return;
	}

	// Written under another name until it is whole, so a stopped download never looks like a finished file.
	DownloadPartFile = Download.File + TEXT(".part");
	IFileManager::Get().MakeDirectory(*Folder, true);
	FArchive* Writer = IFileManager::Get().CreateFileWriter(*DownloadPartFile);
	if (!Writer)
	{
		FailDownload(TEXT("The launcher cannot write into this project's folder. Check that the project is not read-only."));
		return;
	}
	DownloadStream = MakeShareable(Writer);

	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	DownloadRequest = Request;
	Request->SetURL(CloudUrl() + Item->DownloadPath);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Token);
	// A large file on a slow line can take hours; what ends a dead download is a minute without any data.
	Request->SetTimeout(48.0f * 60.0f * 60.0f);
	Request->SetActivityTimeout(60.0f);
	Request->SetResponseBodyReceiveStream(DownloadStream.ToSharedRef());
	TWeakPtr<FACFLauncherClient> WeakSelf = AsShared();
	Request->OnRequestProgress64().BindLambda([WeakSelf](FHttpRequestPtr Running, uint64, uint64 BytesReceived)
	{
		const TSharedPtr<FACFLauncherClient> Self = WeakSelf.Pin();
		if (Self.IsValid() && Self->DownloadRequest == Running) { Self->Download.Received = static_cast<int64>(BytesReceived); }
	});
	Request->OnProcessRequestComplete().BindLambda([WeakSelf](FHttpRequestPtr Finished, FHttpResponsePtr Response, bool bSucceeded)
	{
		if (const TSharedPtr<FACFLauncherClient> Self = WeakSelf.Pin()) { Self->FinishDownload(Finished, Response, bSucceeded); }
	});

	Download.State = EACFLauncherDownloadState::Running;
	Changed.Broadcast();
	if (!Request->ProcessRequest())
	{
		DownloadRequest.Reset();
		FailDownload(TEXT("The download could not start. Check your connection and try again."));
	}
}

void FACFLauncherClient::CancelDownload()
{
	if (Download.State != EACFLauncherDownloadState::Running || !DownloadRequest.IsValid()) { return; }
	bDownloadCancelled = true;
	// Ends through FinishDownload, which removes the unfinished file.
	DownloadRequest->CancelRequest();
}

void FACFLauncherClient::FinishDownload(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded)
{
	if (Request != DownloadRequest) { return; }
	DownloadRequest.Reset();
	bool bWritten = false;
	if (DownloadStream.IsValid())
	{
		// Close first: a full disk can surface only when the last bytes are flushed.
		bWritten = DownloadStream->Close() && !DownloadStream->IsError();
		DownloadStream.Reset();
	}
	const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
	const int64 OnDisk = IFileManager::Get().FileSize(*DownloadPartFile);
	if (bDownloadCancelled)
	{
		FailDownload(TEXT("Download cancelled."));
	}
	else if (!bWritten)
	{
		// Checked before the connection: a disk that fills up also ends the transfer.
		FailDownload(TEXT("The download could not be saved. Check the free space on that disk and try again."));
	}
	else if (Code == 401 || Code == 403 || Code == 404)
	{
		FailDownload(TEXT("This item is no longer available to your account. Press Refresh."));
	}
	else if (!bSucceeded || Code != 200)
	{
		FailDownload(TEXT("The download stopped before it finished. Check your connection and try again."));
	}
	else if (OnDisk <= 0 || (Download.Total > 0 && OnDisk != Download.Total))
	{
		// The list said one size and another arrived: the file was replaced on the cloud in the meantime.
		FailDownload(TEXT("This item changed while it was downloading. Press Refresh and try again."));
	}
	else if (!IFileManager::Get().Move(*Download.File, *DownloadPartFile, true))
	{
		FailDownload(TEXT("The download could not be saved in this project's folder. Check that the project is not read-only and try again."));
	}
	else
	{
		DownloadPartFile.Reset();
		Download.Received = OnDisk;
		Changed.Broadcast();
		QueueInstall();
	}
}

void FACFLauncherClient::QueueInstall()
{
	// On the next tick, not from inside the answer to a request: the install opens a window and can take minutes.
	FTSTicker::GetCoreTicker().RemoveTicker(InstallTicker);
	InstallTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FACFLauncherClient::RunInstall), 0.0f);
}

bool FACFLauncherClient::RunInstall(float)
{
	InstallTicker.Reset();
	if (bInstalling || Download.State != EACFLauncherDownloadState::Running) { return false; }
	const TSharedRef<FACFLauncherClient> KeepAlive = AsShared();
	TGuardValue<bool> Guard(bInstalling, true);

	// Replacing content under a running game would pull it from under the game. The download is kept for when Play stops.
	if (GEditor && GEditor->IsPlaySessionInProgress())
	{
		Download.State = EACFLauncherDownloadState::Failed;
		Download.Message = TEXT("Downloaded. Stop Play, then press Install to finish; it will not be downloaded again.");
		Changed.Broadcast();
		return false;
	}

	const FACFLauncherInstallResult Result = ACFLauncherInstaller::Install(PendingInstall);
	if (Result.bInstalled || Result.bArchiveUnusable)
	{
		IFileManager::Get().Delete(*PendingInstall.ZipFile, false, true, true);
	}
	Download.State = Result.bInstalled ? EACFLauncherDownloadState::Done : EACFLauncherDownloadState::Failed;
	Download.Message = Result.Message;
	Changed.Broadcast();
	return false;
}

void FACFLauncherClient::FailDownload(const FString& Why)
{
	if (DownloadStream.IsValid())
	{
		DownloadStream->Close();
		DownloadStream.Reset();
	}
	if (!DownloadPartFile.IsEmpty()) { IFileManager::Get().Delete(*DownloadPartFile, false, true, true); }
	DownloadPartFile.Reset();
	Download.State = EACFLauncherDownloadState::Failed;
	Download.Message = Why;
	Changed.Broadcast();
}
