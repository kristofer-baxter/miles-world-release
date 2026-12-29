using UnrealBuildTool;

public class MilesWorldEditorTarget : TargetRules
{
    public MilesWorldEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("MilesWorld");
    }
}
