using UnrealBuildTool;

public class ZombiesVsAC130 : ModuleRules
{
	public ZombiesVsAC130(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false; // the files share short helper names, so each must compile on its own
		PublicDependencyModuleNames.AddRange(new string[] {
			"RenderCore", "RHI", "Core", "CoreUObject", "Engine", "InputCore", "PhysicsCore",
			"MeshDescription", "StaticMeshDescription", "MeshConversion", "ProceduralMeshComponent", "DeveloperSettings", "AudioMixer", "Slate", "SlateCore"
		});
		// Windows' own MP3 decoder
		if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.AddRange(new string[] { "mfplat.lib", "mfreadwrite.lib", "mfuuid.lib" });
	}
}
