using UnrealBuildTool;

public class PangeaQuests : ModuleRules
{
	public PangeaQuests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"GameplayTags",
				"AGSGraphRuntime",
				"AscentCoreInterfaces",
				"AscentQuestSystem",
				"AscentSaveSystem",
				"InventorySystem",
				"PangeaCore"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"AIModule",
				"NavigationSystem",
				"NetCore",
				"AdvancedRPGSystem",
				"AIFramework",
				"AscentCombatFramework",
				"AscentMapsSystem",
				"AscentDialogueSystem",
				"AscentGASRuntime",
				"AscentUINavigationSystem",
				"CharacterController"
			}
		);
	}
}
