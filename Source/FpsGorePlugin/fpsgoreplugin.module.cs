using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsGorePluginModule : ModuleRules
{
    public FpsGorePluginModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Source/FpsGorePlugin", "FpsGorePCH.h", "BUILDSYSTEM_BUILDING_FPSGOREPLUGIN_LIB");

        // these must be built beside this package
        PlasmaPackageSdk.AddSiblingPluginImport(this, context, "plasma.gore", "plGorePlugin");
        PlasmaPackageSdk.AddSiblingPluginImport(this, context, "plasma.fps", "plFpsPlugin");
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
    }
}
