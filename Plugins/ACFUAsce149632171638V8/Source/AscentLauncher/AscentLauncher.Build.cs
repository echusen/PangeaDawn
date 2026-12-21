// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

using UnrealBuildTool;

public class AscentLauncher : ModuleRules
{
	public AscentLauncher(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Slate",
			"SlateCore",
			"InputCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Only for the address of the Yarin cloud the sign-in already uses (UACFAssistantSettings).
			"AscentACFAssistant",
			"DeveloperSettings",
			"Json",
			"HTTP",
			"Projects",
			"UnrealEd",
			"ToolMenus",
			"WorkspaceMenuStructure",
			"ApplicationCore",
			// Opens the downloaded archives.
			"FileUtilities",
			// Shows what was installed in the Content Browser without a restart.
			"AssetRegistry"
		});

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			// DPAPI (crypt32) opens and seals the saved sign-in, the same way the Yarin panel does.
			PublicSystemLibraries.Add("crypt32.lib");
		}
	}
}
