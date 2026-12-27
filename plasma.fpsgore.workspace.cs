// #pl-version 1

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class PlasmaFpsGoreWorkspace : WorkspaceRules
{
    public PlasmaFpsGoreWorkspace(BuildContext context) : base(context)
    {
        TargetNames.Add("FpsGorePlugin");
        TargetNames.Add("FpsGoreTest");
    }
}
