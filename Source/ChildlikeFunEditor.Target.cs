using UnrealBuildTool;

public class ChildlikeFunEditorTarget : TargetRules
{
    public ChildlikeFunEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("ChildlikeFun");
    }
}
