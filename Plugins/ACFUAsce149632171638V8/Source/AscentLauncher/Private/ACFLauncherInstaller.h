// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** One downloaded archive to unpack into the open project. */
struct FACFLauncherInstallRequest
{
	FString ZipFile;
	FString ItemId;
	FString ItemName;
	FString Version;
	/** The folders the cloud said this item puts in Content. The archive may hold these and no others. */
	TArray<FString> ContentFolders;
	/** Also install the project settings a sample brings. Never set for an extension. */
	bool bInstallConfig = false;
};

struct FACFLauncherInstallResult
{
	bool bInstalled = false;
	bool bCancelled = false;
	/** The archive itself is at fault: it is deleted, so the next attempt fetches it again. */
	bool bArchiveUnusable = false;
	/** Something already in the project was replaced, so the Editor still holds the old version in memory. */
	bool bRestartAdvised = false;
	/** What the person reads on the card. */
	FString Message;
};

/**
 * Unpacks a launcher archive into the open project:
 *   Content/<Folder>/... -> the project's Content/<Folder>, replacing a folder of that name;
 *   Config/....ini       -> the project's Config, only when asked for.
 * The new folders are unpacked beside the project first, so a damaged archive or a cancel changes nothing.
 */
namespace ACFLauncherInstaller
{
	/** The open project's Content folder, as a full path. */
	FString ProjectContentDir();
	/** Where archives wait between download and install: inside the project, on its disk. */
	FString DownloadsDir();
	/** Letters, digits, _ and -, and not a folder Unreal keeps for itself: the only names ever created or deleted in Content. */
	bool IsContentFolderName(const FString& Name);
	/** Which of these folders are already in the project's Content. */
	TArray<FString> ExistingFolders(const TArray<FString>& Folders);
	/** The version of this item the project has, from the note left at install; empty when it is not installed. */
	FString InstalledVersion(const FString& ItemId, const TArray<FString>& Folders);
	/** Shows a progress window with Cancel and blocks until done. Game thread only. */
	FACFLauncherInstallResult Install(const FACFLauncherInstallRequest& Request);
}
