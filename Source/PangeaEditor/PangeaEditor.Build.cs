using UnrealBuildTool;

/** Editor-only tooling for Pangea content (graph fix-ups the vendor tools do not expose). */
public class PangeaEditor : ModuleRules
{
    public PangeaEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
                "Engine",
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "AGSGraphEditor",
                "AGSGraphRuntime",
                "UnrealEd",
            }
        );
    }
}
