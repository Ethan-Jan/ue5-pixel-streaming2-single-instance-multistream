using UnrealBuildTool;
using System.Collections.Generic;

public class FactoryCloudTarget : TargetRules
{
    public FactoryCloudTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("FactoryCloud");
    }
}
