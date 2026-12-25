using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsGorePluginTarget : TargetRules
{
    public FpsGorePluginTarget(BuildContext context) : base(context)
    {
        Type = TargetType.SharedLibrary;
        OutputName = "plFpsGorePlugin";
        OutputDirectory = PlasmaPackageSdk.PackageBinaryDirectory(context);
        UsePCHFiles = true;
        UseUnityBuild = true;
        UseAdaptiveUnityBuild = true;
        UseIncrementalLinking = true;
        ExtraModules.Add("FpsGorePluginModule");
    }
}
