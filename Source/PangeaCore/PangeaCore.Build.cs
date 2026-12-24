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
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "AscentGASRuntime",
                "AscentUINavigationSystem",
                "Slate",
                "SlateCore"
            }
        );
    }
}
