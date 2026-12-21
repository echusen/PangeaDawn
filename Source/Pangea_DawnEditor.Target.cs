using UnrealBuildTool;
using System.Collections.Generic;

public class Pangea_DawnEditorTarget : TargetRules
{
	public Pangea_DawnEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;

		ExtraModuleNames.Add("Pangea_Dawn");
		ExtraModuleNames.Add("PangeaEditor");
		ExtraModuleNames.Add("PangeaQuests");
		RegisterModulesCreatedByRider();
	}

	private void RegisterModulesCreatedByRider()
	{
		ExtraModuleNames.AddRange(new string[]
		{
			"PangeaBaseUpgradeSystem",
			"PangeaCore"
		});
	}
}