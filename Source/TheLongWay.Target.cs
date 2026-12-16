using UnrealBuildTool;
using System.Collections.Generic;

public class TheLongWayTarget : TargetRules
{
    public TheLongWayTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("TheLongWay");
    }
}
