using UnrealBuildTool;

public class RoyalRescueTarget : TargetRules
{
    public RoyalRescueTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("RoyalRescue");
    }
}
