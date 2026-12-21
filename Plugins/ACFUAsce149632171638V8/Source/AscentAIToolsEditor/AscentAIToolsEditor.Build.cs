// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

using UnrealBuildTool;

public class AscentAIToolsEditor : ModuleRules
{
	public AscentAIToolsEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"Foliage",
				"GameplayTags",
				"Landscape",
				"ToolsetRegistry",
			}
			);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"UnrealEd",
				"AssetRegistry",
				"KismetCompiler",
				"GameplayAbilities",
				"InventorySystem",
				"ActionsSystem",
				"AscentGASRuntime",
				"AscentCombatFramework",
				"AIFramework",
				// ELocomotionState and ERotationMode live here; StaticEnum<T> is exported by the owning module.
				"CharacterController",
				"CraftingSystem",
				"AscentBuildingSystem",
			}
			);
	}
}
