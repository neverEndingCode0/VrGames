using UnrealBuildTool;

public class ChildlikeFun : ModuleRules
{
    public ChildlikeFun(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "EnhancedInput", "HeadMountedDisplay", "XRBase", "PhysicsCore", "ProceduralMeshComponent" });
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "Projects", "UnrealEd" });
        }
        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "AndroidPermission", "EyeTracker", "OpenXRHMD", "PICOOpenXRHandTracking" });
        }
    }
}
