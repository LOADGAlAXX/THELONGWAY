using UnrealBuildTool;
using System.Collections.Generic;

public class TheLongWayEditorTarget : TargetRules
{
    public TheLongWayEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("TheLongWay");
    }
}
