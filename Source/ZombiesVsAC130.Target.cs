using UnrealBuildTool;

public class ZombiesVsAC130Target : TargetRules
{
	public ZombiesVsAC130Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ZombiesVsAC130");
	}
}
