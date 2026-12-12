using UnrealBuildTool;
public class NightShiftEditorTarget : TargetRules {
    public NightShiftEditorTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("NightShift");
    }
}
