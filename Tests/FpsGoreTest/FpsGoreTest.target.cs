using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

/// Headless checks for the messages between health, gore and weapons. A console program without a window:
/// run it with the SDK's Binaries/<platform>_<config> directory on PATH.
public class FpsGoreTestTarget : TargetRules
{
    public FpsGoreTestTarget(BuildContext context) : base(context)
    {
        Type = TargetType.Executable;
        OutputName = "FpsGoreTest";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = false;
        UseUnityBuild = false;
        TargetDependencies.Add("FpsGorePlugin");
        ExtraModules.Add("FpsGoreTestModule");
    }
}
