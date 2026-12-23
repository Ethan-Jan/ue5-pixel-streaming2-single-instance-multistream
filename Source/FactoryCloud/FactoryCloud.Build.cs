// 模块构建规则：声明本项目依赖的引擎模块，以及 Pixel Streaming 2 对外公开的 API 模块。
// 只依赖公共 API，没有 fork 或改动引擎插件源码。
using UnrealBuildTool;

public class FactoryCloud : ModuleRules
{
    public FactoryCloud(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // 显式共享预编译头，避免各文件重复编译引擎头。

        // PixelCapture 提供采集帧类型；PixelStreaming2* 提供 CreateStreamer / VideoProducer / InputHandler。
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "RHI",
            "RenderCore",
            "Slate",
            "SlateCore",
            "ApplicationCore",
            "PixelCapture",
            "PixelStreaming2",
            "PixelStreaming2Core",
            "PixelStreaming2Input",
            // Json/JsonUtilities 用于解析后管 emitCommand 发来的命令 JSON。
            "Json",
            "JsonUtilities"
        });
    }
}
