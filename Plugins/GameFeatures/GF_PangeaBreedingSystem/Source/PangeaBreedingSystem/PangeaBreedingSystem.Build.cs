// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class PangeaBreedingSystem : ModuleRules
{
	public PangeaBreedingSystem(ReadOnlyTargetRules Target) : base(Target)
	{
		PrivateDependencyModuleNames.AddRange(new string[] { "AscentUINavigationSystem", "CommonUI", "StatusEffectSystem", "ActionsSystem", "AdvancedRPGSystem", "GameplayAbilities", "AscentCombatFramework", "PangeaDinosaurAI" });
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "AscentGASRuntime" }); // Editor-only hatching/save regression.
		}

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "DeveloperSettings", "InputCore", "EnhancedInput", "InventorySystem", "UMG", "PangeaCore", "GameplayTags", "AscentCoreInterfaces", "AscentSaveSystem" });
	}
}
