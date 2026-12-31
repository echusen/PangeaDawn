// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class PangeaDinosaurAI : ModuleRules
{
	public PangeaDinosaurAI(ReadOnlyTargetRules Target) : base(Target)
	{
		PrivateDependencyModuleNames.AddRange(new string[] { "AIModule", "NavigationSystem", "MountSystem", "CharacterController", "CollisionsManager", "InventorySystem", "GameplayAbilities", "GameplayTasks", "AscentTargetingSystem", "AscentUITools", "Slate", "SlateCore" });
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd" }); // PIE/save regression tests.
		}

		// Public headers derive from ACF character/initializer and expose save/interaction interfaces.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayTags", "PangeaCore", "ModularGameplay", "AscentCombatFramework", "AscentSaveSystem", "AscentCoreInterfaces", "AdvancedRPGSystem", "AscentGASRuntime", "UMG", "DeveloperSettings", "AIFramework", "ActionsSystem" });
	}
}
