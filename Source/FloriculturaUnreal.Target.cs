using UnrealBuildTool;

public class FloriculturaUnrealTarget : TargetRules
{
	public FloriculturaUnrealTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("FloriculturaUnreal");
	}
}
