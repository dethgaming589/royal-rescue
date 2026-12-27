using UnrealBuildTool;

public class RoyalRescueEditorTarget : TargetRules
{
    public RoyalRescueEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("RoyalRescue");
    }
}
