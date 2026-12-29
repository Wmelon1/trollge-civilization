using UnrealBuildTool;

public class TrollgeCivilizationTarget : TargetRules
{
	public TrollgeCivilizationTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("TrollgeCivilization");
	}
}
