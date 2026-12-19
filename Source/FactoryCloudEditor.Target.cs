using UnrealBuildTool;
using System.Collections.Generic;

public class FactoryCloudEditorTarget : TargetRules
{
    public FactoryCloudEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("FactoryCloud");
    }
}
