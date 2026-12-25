using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FpsGoreTestModule : ModuleRules
{
    public FpsGoreTestModule(BuildContext context) : base(context)
    {
        PlasmaPackageSdk.ConfigurePackageModule(this, context, "Tests/FpsGoreTest", "FpsGoreTestPCH.h", "BUILDSYSTEM_BUILDING_FPSGORETEST_LIB");
        PlasmaPackageSdk.AddPackagePluginImport(this, context, "Source/FpsGorePlugin", "plFpsGorePlugin");
        PlasmaPackageSdk.AddSiblingPluginImport(this, context, "plasma.gore", "plGorePlugin");
        PlasmaPackageSdk.AddSiblingPluginImport(this, context, "plasma.fps", "plFpsPlugin");
        PlasmaPackageSdk.ConfigureJoltSibling(this, context);
    }
}
