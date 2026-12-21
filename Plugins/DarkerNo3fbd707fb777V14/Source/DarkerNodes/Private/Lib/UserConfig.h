/* Copyright (C) 2021 Hugo ATTAL - All Rights Reserved
* This plugin is downloadable from the Unreal Engine Marketplace
*/

#pragma once

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Per-user file shared across projects and engine versions, as the plugin folder can be read-only
namespace DNUserConfig
{
	inline const FString& GetFilePath()
	{
		static const FString FilePath = FConfigCacheIni::NormalizeConfigIniPath(
			FPaths::Combine(FPlatformProcess::UserSettingsDir(), TEXT("UnrealEngine"), TEXT("DarkerNodes"), TEXT("DarkerNodes.ini")));
		return FilePath;
	}

	inline FString GetLegacyGlobalSettingsPath()
	{
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("DarkerNodes"));
		return Plugin.IsValid() ? Plugin->GetBaseDir() / TEXT("Settings.ini") : FString();
	}

	inline void LoadWritable()
	{
		// Files loaded on demand by GConfig are flagged NoSave, which silently drops later writes
		if (FConfigFile* File = GConfig->Find(GetFilePath()))
		{
			File->NoSave = false;
		}
	}

	inline void Initialize()
	{
		const FString& FilePath = GetFilePath();
		if (!FPaths::FileExists(FilePath))
		{
			const FString LegacyFilePath = GetLegacyGlobalSettingsPath();
			if (!LegacyFilePath.IsEmpty() && FPaths::FileExists(LegacyFilePath))
			{
				IFileManager::Get().Copy(*FilePath, *LegacyFilePath);
			}
			else
			{
				FFileHelper::SaveStringToFile(FString(), *FilePath);
			}
		}

		LoadWritable();
	}

	inline bool HasGlobalSettings(const UObject* Settings)
	{
		return GConfig->DoesSectionExist(*Settings->GetClass()->GetPathName(), GetFilePath());
	}

	inline void ReloadFromDisk()
	{
		GConfig->UnloadFile(GetFilePath());
		LoadWritable();
	}
}
