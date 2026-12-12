using UnrealBuildTool;
public class NightShiftTarget : TargetRules {
    public NightShiftTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("NightShift");
    }
}
