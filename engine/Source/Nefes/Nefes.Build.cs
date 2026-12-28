using UnrealBuildTool;

public class Nefes : ModuleRules
{
	public Nefes(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;
		bUseUnity = false;
		PublicIncludePaths.Add(ModuleDirectory);
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "RenderCore", "RHI", "Projects", "Slate", "SlateCore", "ProceduralMeshComponent", "AudioMixer", "ImageWrapper", "MeshDescription", "StaticMeshDescription", "AssetRegistry" });
	}
}
