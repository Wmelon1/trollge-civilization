using System;
using System.IO;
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
			"AnimationCore", "OnlineSubsystem", "OnlineSubsystemUtils", "Sockets", "Niagara", "RenderCore", "RHI", "Json", "JsonUtilities", "HTTP", "ApplicationCore"
		});

		DynamicallyLoadedModuleNames.Add("OnlineSubsystemNull");

		// NVIDIA's plugins are not part of the repository (see Plugins/Install-NVIDIA.ps1); without them the game has no DLSS
		bool bNvidia = Target.Platform == UnrealTargetPlatform.Win64 && Target.ProjectFile != null
			&& Directory.Exists(Path.Combine(Target.ProjectFile.Directory.FullName, "Plugins", "NVIDIA", "StreamlineDLSSG"));
		PrivateDefinitions.Add("TC_NVIDIA=" + (bNvidia ? "1" : "0"));
		// a game with DLSS must show NVIDIA's name on the splash screen, a game without must not
		if (Target.ProjectFile != null)
		{
			string Root = Target.ProjectFile.Directory.FullName, From = Path.Combine(Root, "SourceArt", "Splash", bNvidia ? "Splash_NVIDIA.bmp" : "Splash.bmp"), To = Path.Combine(Root, "Content", "Splash", "Splash.bmp");
			if (File.Exists(From) && (!File.Exists(To) || !File.ReadAllBytes(From).AsSpan().SequenceEqual(File.ReadAllBytes(To))))
			{
				Directory.CreateDirectory(Path.GetDirectoryName(To));
				File.Copy(From, To, true);
			}
		}
		if (bNvidia)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "DLSSBlueprint", "StreamlineBlueprint", "StreamlineDLSSGBlueprint", "StreamlineReflexBlueprint" });
			// their licence travels with their files
			RuntimeDependencies.Add("$(ProjectDir)/Binaries/Win64/NVIDIA-RTX-LICENSE.txt", "$(ProjectDir)/Plugins/NVIDIA/DLSS/Source/ThirdParty/NGX/LICENSE.txt", StagedFileType.NonUFS);
		}
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
