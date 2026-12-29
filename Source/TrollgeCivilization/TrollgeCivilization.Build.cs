using UnrealBuildTool;

public class TrollgeCivilization : ModuleRules
{
	public TrollgeCivilization(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Slate", "SlateCore", "UMG",
			"NavigationSystem", "Navmesh", "AIModule", "Landscape", "Foliage", "PhysicsCore", "Chaos", "NetCore",
			"AnimationCore", "OnlineSubsystem", "OnlineSubsystemUtils", "Sockets", "Niagara", "RenderCore", "RHI", "Json", "JsonUtilities", "ApplicationCore"
		});

		DynamicallyLoadedModuleNames.Add("OnlineSubsystemNull");
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
