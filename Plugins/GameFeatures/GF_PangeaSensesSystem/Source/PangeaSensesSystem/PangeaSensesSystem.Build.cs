using UnrealBuildTool;

public class PangeaSensesSystem : ModuleRules
{
	public PangeaSensesSystem(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "DeveloperSettings", "GameplayTags", "AIModule", "AIFramework", "AscentCombatFramework", "PangeaCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "ActionsSystem", "AdvancedRPGSystem", "AscentCoreInterfaces", "AscentGASRuntime", "CharacterController", "GameplayTasks", "NavigationSystem", "Niagara", "PangeaDinosaurAI" });
	}
}
