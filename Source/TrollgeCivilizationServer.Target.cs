using UnrealBuildTool;

/** A server nobody sits in front of. Needs an engine built from source, the one from Epic's launcher cannot build servers (Docs/SERVER.md). */
public class TrollgeCivilizationServerTarget : TargetRules
{
	public TrollgeCivilizationServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("TrollgeCivilization");
		// the log is all that can be seen of a server
		BuildEnvironment = TargetBuildEnvironment.Unique;
		bUseLoggingInShipping = true;
	}
}
