// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFLauncherInstaller.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "FileUtilities/ZipArchiveReader.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"

#define LOCTEXT_NAMESPACE "ACFLauncherInstaller"

namespace
{
	// Left in every installed folder: which item put it there and at which version. A file Unreal does not treat as an asset.
	const TCHAR* NoteFileName = TEXT(".launcher-item");
	const TCHAR* ContentPrefix = TEXT("Content/");
	const TCHAR* ConfigPrefix = TEXT("Config/");

	FString WorkDir()
	{
		// Beside Content, on the same disk: moving a finished folder into Content is then a rename, not a copy.
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Launcher"));
	}

	// A name from the archive that is safe to append to a folder: relative, no way up or out, nothing Windows would rewrite.
	bool IsPlainRelativePath(const FString& Name)
	{
		if (Name.IsEmpty() || Name.StartsWith(TEXT("/")) || Name.Contains(TEXT("\\")) || Name.Contains(TEXT(":"))) { return false; }
		for (const TCHAR Character : Name)
		{
			// The Editor's zip reader does not decode names outside ASCII, so one of those would be written under a wrong name.
			if (Character < 0x20 || Character > 0x7E) { return false; }
		}
		TArray<FString> Parts;
		Name.ParseIntoArray(Parts, TEXT("/"), false);
		for (const FString& Part : Parts)
		{
			if (Part.IsEmpty() || Part == TEXT(".") || Part == TEXT("..") || Part.EndsWith(TEXT(" ")) || Part.EndsWith(TEXT("."))) { return false; }
		}
		return true;
	}

	FACFLauncherInstallResult Unusable(const FText& Name)
	{
		FACFLauncherInstallResult Result;
		Result.bArchiveUnusable = true;
		Result.Message = FText::Format(LOCTEXT("Unusable", "{0} could not be installed: the download is damaged or was not prepared correctly. Nothing was changed. Press Install to fetch it again; if it keeps happening, tell support."), Name).ToString();
		return Result;
	}
}

FString ACFLauncherInstaller::ProjectContentDir()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir());
}

FString ACFLauncherInstaller::DownloadsDir()
{
	return WorkDir() / TEXT("Downloads");
}

bool ACFLauncherInstaller::IsContentFolderName(const FString& Name)
{
	if (Name.IsEmpty() || Name.Len() > 64 || !FChar::IsAlnum(Name[0])) { return false; }
	for (const TCHAR Character : Name)
	{
		const bool bPlain = (Character >= TEXT('A') && Character <= TEXT('Z')) || (Character >= TEXT('a') && Character <= TEXT('z'))
			|| (Character >= TEXT('0') && Character <= TEXT('9')) || Character == TEXT('_') || Character == TEXT('-');
		if (!bPlain) { return false; }
	}
	return !Name.Equals(TEXT("Developers"), ESearchCase::IgnoreCase) && !Name.Equals(TEXT("Collections"), ESearchCase::IgnoreCase);
}

TArray<FString> ACFLauncherInstaller::ExistingFolders(const TArray<FString>& Folders)
{
	TArray<FString> Existing;
	const FString Content = ProjectContentDir();
	for (const FString& Folder : Folders)
	{
		if (IsContentFolderName(Folder) && IFileManager::Get().DirectoryExists(*(Content / Folder))) { Existing.Add(Folder); }
	}
	return Existing;
}

FString ACFLauncherInstaller::InstalledVersion(const FString& ItemId, const TArray<FString>& Folders)
{
	// Editions of one product install the same folders, and one of them may add a folder of its own. So the item is
	// in the project only when every one of its folders carries its note: a folder left behind by another edition,
	// or taken over by one, does not make it installed.
	const FString Content = ProjectContentDir();
	FString Version;
	for (const FString& Folder : Folders)
	{
		if (!IsContentFolderName(Folder)) { return FString(); }
		const FString NoteFile = Content / Folder / NoteFileName;
		FString Note;
		// Looked up on every redraw of the list, so a missing note must not reach LoadFileToString, which logs a warning for it.
		if (IFileManager::Get().FileSize(*NoteFile) <= 0 || !FFileHelper::LoadFileToString(Note, *NoteFile)) { return FString(); }
		TArray<FString> Lines;
		Note.ParseIntoArrayLines(Lines);
		if (Lines.Num() < 2 || Lines[0] != ItemId) { return FString(); }
		if (Version.IsEmpty()) { Version = Lines[1]; }
	}
	return Version;
}

FACFLauncherInstallResult ACFLauncherInstaller::Install(const FACFLauncherInstallRequest& Request)
{
	IPlatformFile& Files = FPlatformFileManager::Get().GetPlatformFile();
	const FText Name = FText::FromString(Request.ItemName);
	const FString Content = ProjectContentDir();
	const FString Stage = WorkDir() / TEXT("Stage") / Request.ItemId;
	const FString Replaced = WorkDir() / TEXT("Replaced") / Request.ItemId;
	FACFLauncherInstallResult Result;

	for (const FString& Folder : Request.ContentFolders)
	{
		if (!IsContentFolderName(Folder)) { return Unusable(Name); }
	}

	// ---- 1. What is in the archive. The reader owns the file handle from here on.
	FZipArchiveReader Reader(Files.OpenRead(*Request.ZipFile));
	if (!Reader.IsValid()) { return Unusable(Name); }
	TArray<FString> ContentEntries;
	TArray<FString> ConfigEntries;
	TSet<FString> FoldersFound;
	TArray<FString> Names = Reader.GetFileNames();
	Names.Sort();
	for (const FString& Entry : Names)
	{
		// A folder entry holds nothing: folders are created from the files inside them.
		if (Entry.EndsWith(TEXT("/"))) { continue; }
		if (!IsPlainRelativePath(Entry)) { return Unusable(Name); }
		if (Entry.StartsWith(ContentPrefix, ESearchCase::CaseSensitive))
		{
			TArray<FString> Parts;
			Entry.ParseIntoArray(Parts, TEXT("/"), false);
			// Only folders the cloud announced, and the person agreed to, are ever created or replaced.
			if (Parts.Num() < 3 || !Request.ContentFolders.Contains(Parts[1])) { return Unusable(Name); }
			FoldersFound.Add(Parts[1]);
			ContentEntries.Add(Entry);
		}
		else if (Entry.StartsWith(ConfigPrefix, ESearchCase::CaseSensitive))
		{
			if (Request.bInstallConfig && Entry.EndsWith(TEXT(".ini"), ESearchCase::IgnoreCase)) { ConfigEntries.Add(Entry); }
		}
		else
		{
			return Unusable(Name);
		}
	}
	// An announced folder with nothing in it would delete the old one and put nothing back.
	if (ContentEntries.IsEmpty() || FoldersFound.Num() != Request.ContentFolders.Num()) { return Unusable(Name); }

	// ---- 2. Unpack beside the project. Until the swap below, the project is untouched.
	FScopedSlowTask Task(static_cast<float>(ContentEntries.Num() + ConfigEntries.Num() + 1), FText::Format(LOCTEXT("Installing", "Installing {0}..."), Name));
	Task.MakeDialog(true);
	Files.DeleteDirectoryRecursively(*Stage);
	Files.DeleteDirectoryRecursively(*Replaced);
	const auto CleanUp = [&Files, &Stage, &Replaced]()
	{
		Files.DeleteDirectoryRecursively(*Stage);
		Files.DeleteDirectoryRecursively(*Replaced);
	};

	TArray<FString> Entries = ContentEntries;
	Entries.Append(ConfigEntries);
	TArray<uint8> Bytes;
	for (const FString& Entry : Entries)
	{
		if (Task.ShouldCancel())
		{
			CleanUp();
			Result.bCancelled = true;
			Result.Message = LOCTEXT("Cancelled", "Install cancelled. Nothing was changed. Press Install to continue; the download is kept.").ToString();
			return Result;
		}
		Task.EnterProgressFrame(1.0f);
		if (!Reader.TryReadFile(Entry, Bytes))
		{
			CleanUp();
			return Unusable(Name);
		}
		if (!FFileHelper::SaveArrayToFile(Bytes, *(Stage / Entry)))
		{
			CleanUp();
			Result.Message = FText::Format(LOCTEXT("NoRoom", "{0} could not be unpacked. Check the free space on the project's disk and press Install again; the download is kept. Nothing was changed."), Name).ToString();
			return Result;
		}
	}
	for (const FString& Folder : Request.ContentFolders)
	{
		FFileHelper::SaveStringToFile(Request.ItemId + TEXT("\n") + Request.Version + TEXT("\n"), *(Stage / TEXT("Content") / Folder / NoteFileName));
	}

	// ---- 3. Swap: each old folder moves out and its new one moves in. If one cannot, everything is put back.
	Task.EnterProgressFrame(1.0f, LOCTEXT("Placing", "Putting the new folders in place..."));
	TArray<FString> MovedOut;
	TArray<FString> MovedIn;
	FString Blocked;
	for (const FString& Folder : Request.ContentFolders)
	{
		const FString Target = Content / Folder;
		if (Files.DirectoryExists(*Target))
		{
			Files.CreateDirectoryTree(*Replaced);
			// Windows refuses to move a folder while a file in it is open, so this is also the test for "in use", and it changes nothing when it fails.
			if (!Files.MoveFile(*(Replaced / Folder), *Target))
			{
				Blocked = Folder;
				break;
			}
			MovedOut.Add(Folder);
		}
		const FString Staged = Stage / TEXT("Content") / Folder;
		// A copy is the fallback for a project whose Saved folder sits on another disk than its Content.
		if (!Files.MoveFile(*Target, *Staged) && !Files.CopyDirectoryTree(*Target, *Staged, true))
		{
			Files.DeleteDirectoryRecursively(*Target);
			Blocked = Folder;
			break;
		}
		MovedIn.Add(Folder);
	}
	if (!Blocked.IsEmpty())
	{
		for (const FString& Folder : MovedIn) { Files.DeleteDirectoryRecursively(*(Content / Folder)); }
		bool bRestored = true;
		for (const FString& Folder : MovedOut) { bRestored &= Files.MoveFile(*(Content / Folder), *(Replaced / Folder)); }
		Files.DeleteDirectoryRecursively(*Stage);
		if (bRestored)
		{
			Files.DeleteDirectoryRecursively(*Replaced);
			Result.Message = FText::Format(LOCTEXT("InUse", "{0} was not installed: the folder Content/{1} is in use. Close any level or asset from it (or restart the Editor) and press Install again; the download is kept. Nothing was changed."),
				Name, FText::FromString(Blocked)).ToString();
		}
		else
		{
			// Never deleted in this case: it is the only copy of what was in Content.
			Result.Message = FText::Format(LOCTEXT("NotRestored", "{0} was not installed, and your previous folders could not be put back. They are safe in:\n{1}\nMove them back into the project's Content folder by hand."),
				Name, FText::FromString(Replaced)).ToString();
		}
		return Result;
	}

	// ---- 4. Project settings, when the person asked for them. The files they replace are kept.
	int32 SettingsWritten = 0;
	int32 SettingsFailed = 0;
	int32 SettingsKept = 0;
	FString SettingsBackup;
	if (!ConfigEntries.IsEmpty())
	{
		const FString Config = FPaths::ConvertRelativePathToFull(FPaths::ProjectConfigDir());
		SettingsBackup = WorkDir() / TEXT("SettingsBackup") / FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S"));
		for (const FString& Entry : ConfigEntries)
		{
			const FString Relative = Entry.RightChop(FCString::Strlen(ConfigPrefix));
			const FString Target = Config / Relative;
			if (IFileManager::Get().FileExists(*Target))
			{
				if (IFileManager::Get().Copy(*(SettingsBackup / Relative), *Target) != COPY_OK)
				{
					// Without its copy the old file is not replaced.
					++SettingsFailed;
					continue;
				}
				++SettingsKept;
			}
			if (IFileManager::Get().Copy(*Target, *(Stage / Entry), true, true) == COPY_OK) { ++SettingsWritten; }
			else { ++SettingsFailed; }
		}
	}

	// ---- 5. The old folders go, and the Content Browser learns about the new ones.
	Files.DeleteDirectoryRecursively(*Stage);
	Files.DeleteDirectoryRecursively(*Replaced);
	TArray<FString> GamePaths;
	for (const FString& Folder : Request.ContentFolders) { GamePaths.Add(TEXT("/Game/") + Folder); }
	FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get().ScanPathsSynchronous(GamePaths, true);

	Result.bInstalled = true;
	Result.bRestartAdvised = !MovedOut.IsEmpty() || SettingsWritten > 0;
	FText Message = MovedOut.IsEmpty()
		? FText::Format(LOCTEXT("Installed", "Installed. It is in the Content Browser under Content/{0}."), FText::FromString(FString::Join(Request.ContentFolders, TEXT(", Content/"))))
		: FText::Format(LOCTEXT("Updated", "Installed version {0}; the previous folders were replaced."), FText::FromString(Request.Version));
	if (SettingsWritten > 0)
	{
		Message = SettingsKept > 0
			? FText::Format(LOCTEXT("WithSettingsKept", "{0} The project settings were installed too; the files they replaced are kept in {1}."), Message, FText::FromString(SettingsBackup))
			: FText::Format(LOCTEXT("WithSettings", "{0} The project settings were installed too."), Message);
	}
	if (SettingsFailed > 0)
	{
		Message = FText::Format(LOCTEXT("SettingsFailed", "{0} Some project settings files could not be written and were left as they were."), Message);
	}
	if (Result.bRestartAdvised)
	{
		Message = FText::Format(LOCTEXT("Restart", "{0} Restart the Editor to finish."), Message);
	}
	Result.Message = Message.ToString();
	return Result;
}

#undef LOCTEXT_NAMESPACE
