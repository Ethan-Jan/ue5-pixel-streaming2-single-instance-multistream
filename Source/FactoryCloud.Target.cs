// 游戏构建目标：打包产物名 FactoryCloud.exe 由本文件名决定，而非 .uproject 文件名。
using UnrealBuildTool;
using System.Collections.Generic;

public class FactoryCloudTarget : TargetRules
{
    public FactoryCloudTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        // 需要一起编译的额外模块（即 Source/FactoryCloud 目录）。
        ExtraModuleNames.Add("FactoryCloud");
    }
}
