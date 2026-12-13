using UnrealBuildTool;
public class NightShift : ModuleRules {
    public NightShift(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.Add("SlateCore");
        RuntimeDependencies.Add("$(ProjectDir)/Content/Voices/*.pcm", StagedFileType.UFS);
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
    }
}
