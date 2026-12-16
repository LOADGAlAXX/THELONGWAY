using UnrealBuildTool;

public class TheLongWay : ModuleRules
{
    public TheLongWay(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "UMG", "SlateCore", "PhysicsCore", "ProceduralMeshComponent", "Foliage"
        });
    }
}
