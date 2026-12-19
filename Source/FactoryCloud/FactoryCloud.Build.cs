using UnrealBuildTool;

public class FactoryCloud : ModuleRules
{
    public FactoryCloud(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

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
            "PixelStreaming2Input"
        });
    }
}
