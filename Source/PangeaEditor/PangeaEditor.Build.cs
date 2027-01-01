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
                "ActionsSystem",
                "AdvancedRPGSystem",
                "AGSGraphEditor",
                "AGSGraphRuntime",
                "AIFramework",
                "AnimationBlueprintLibrary",
                "AppFramework",
                "AscentCheatManager",
                "AscentCombatFramework",
                "AscentCoreInterfaces",
                "AscentGASRuntime",
                "AscentQuestSystem",
                "AscentSaveSystem",
                "AscentTeams",
                "AssetRegistry",
                "AssetTools",
                "CharacterController",
                "CollisionsManager",
                "DeveloperSettings",
                "GameplayAbilities",
                "GameplayTags",
                "GameplayTagsEditor",
                "InputCore",
                "InventorySystem",
                "MotionWarping",
                "MountSystem",
                "NavigationSystem",
                "PangeaCore",
                "PangeaDinosaurAI",
                "PangeaQuests",
                "PhysicsCore",
                "PropertyEditor",
                "Settings",
                "Slate",
                "SlateCore",
                "ToolMenus",
                "UnrealEd",
                "WorkspaceMenuStructure",
            }
        );
    }
}
