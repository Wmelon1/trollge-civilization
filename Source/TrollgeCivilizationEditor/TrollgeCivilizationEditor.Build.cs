using UnrealBuildTool;

public class TrollgeCivilizationEditor : ModuleRules
{
	public TrollgeCivilizationEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "UnrealEd", "Landscape", "LandscapeEditor", "Foliage", "NavigationSystem",
			"AssetTools", "AssetRegistry", "MeshDescription", "StaticMeshDescription", "SkeletalMeshDescription",
			"AnimationCore", "PhysicsUtilities", "PhysicsCore", "RenderCore", "RHI", "SkeletalMeshUtilitiesCommon", "TrollgeCivilization"
		});
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
