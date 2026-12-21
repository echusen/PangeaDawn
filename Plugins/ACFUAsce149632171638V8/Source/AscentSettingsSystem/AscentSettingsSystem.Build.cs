// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

using UnrealBuildTool;

/*
 * The settings entries that belong to an ACF feature: camera distance, lock strength, difficulty.
 *
 * The generic part of the menu lives in the UI modules - the entry base and the game user settings
 * entries in AscentUITools, the page, the rows and the language in AscentUINavigationSystem. This
 * is the only module that is allowed to see both a feature and the UI, so every feature module
 * stays unaware of the menu and can still be sold and built on its own.
 */
public class AscentSettingsSystem : ModuleRules
{
	public AscentSettingsSystem(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"GameplayTags",
				// The entry base and the game user settings the entries read and write.
				"AscentUITools"
			}
			);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"UMG",
				"CommonUI",
				// The features the shipped entries read and write.
				"CinematicCameraManager",
				"AscentTargetingSystem",
				"AscentGASRuntime"
			}
			);

		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
			}
			);
	}
}
