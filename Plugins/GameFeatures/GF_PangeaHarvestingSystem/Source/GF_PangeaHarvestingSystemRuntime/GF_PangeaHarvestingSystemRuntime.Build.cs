// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GF_PangeaHarvestingSystemRuntime : ModuleRules
{
	public GF_PangeaHarvestingSystemRuntime(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"AscentCoreInterfaces",
				"AscentSaveSystem",
				"InventorySystem",
				"UMG"
			});

		PrivateDependencyModuleNames.AddRange(
			new[]
			{
				"ActionsSystem",
				"AscentCombatFramework",
				"AscentMapsSystem",
				"AscentQuestSystem",
				"AscentUINavigationSystem",
				"Chaos",
				"DeveloperSettings",
				"EnhancedInput",
				"GameplayAbilities",
				"GameplayTags",
				"GeometryCollectionEngine",
				"NavigationSystem",
				"Niagara",
				"PangeaCore"
			});
	}
}
