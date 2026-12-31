using UnrealBuildTool;

public class ZombiesVsAC130EditorTarget : TargetRules
{
	public ZombiesVsAC130EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ZombiesVsAC130");
	}
}
