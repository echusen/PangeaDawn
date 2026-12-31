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
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "ActionsSystem",
                "AdvancedRPGSystem",
                "AGSGraphRuntime",
                "AscentUINavigationSystem",
                "AscentUITools",
                "CharacterController",
                "NetCore",
                "Slate",
                "SlateCore"
            }
        );
    }
}
