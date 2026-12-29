using UnrealBuildTool;

public class MilesWorld : ModuleRules
{
    public MilesWorld(ReadOnlyTargetRules target) : base(target)
    {
        bool sourceEdition = System.IO.File.Exists(System.IO.Path.Combine(ModuleDirectory, "SourceEdition.txt"));
        PrivateDefinitions.Add("MILES_SOURCE_EDITION=" + (sourceEdition ? "1" : "0"));
        PublicSystemLibraries.AddRange(new[] { "ws2_32.lib", "iphlpapi.lib", "shell32.lib", "user32.lib" });
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "SlateCore", "Slate", "Engine", "InputCore", "HTTP", "Json", "ProceduralMeshComponent" });
    }
}
