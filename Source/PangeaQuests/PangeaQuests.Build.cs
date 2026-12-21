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
				"AscentQuestSystem"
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
				"AscentDialogueSystem",
				"AscentGASRuntime",
				"AscentUINavigationSystem",
				"CharacterController",
				"InventorySystem"
			}
		);
	}
}
