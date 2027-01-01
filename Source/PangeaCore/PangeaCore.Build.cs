using UnrealBuildTool;

public class PangeaCore : ModuleRules
{
    public PangeaCore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
                "Engine",
                "GameplayTags",
                "UMG",
                "AscentCombatFramework",
                "AscentGASRuntime",
                "GameplayAbilities",
                "DeveloperSettings",
                "AscentSkillTree",
                "AscentUINavigationSystem",
                "CommonUI",
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "ActionsSystem",
                "AdvancedRPGSystem",
                "AGSGraphRuntime",
                "AscentUITools",
                "CharacterController",
                "InputCore",
                "NetCore",
                "Slate",
                "SlateCore"
            }
        );
    }
}
