using UnrealBuildTool;

public class FloriculturaUnrealEditorTarget : TargetRules
{
	public FloriculturaUnrealEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("FloriculturaUnreal");
	}
}
