using UnrealBuildTool;

public class TrollgeCivilizationEditorTarget : TargetRules
{
	public TrollgeCivilizationEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new string[] { "TrollgeCivilization", "TrollgeCivilizationEditor" });
	}
}
