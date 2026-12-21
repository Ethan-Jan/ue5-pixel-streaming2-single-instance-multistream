// 编辑器构建目标：用于 UnrealEditor 中打开工程与编译 C++ 模块。
using UnrealBuildTool;
using System.Collections.Generic;

public class FactoryCloudEditorTarget : TargetRules
{
    public FactoryCloudEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        // 编辑器目标同样加载 FactoryCloud 模块。
        ExtraModuleNames.Add("FactoryCloud");
    }
}
