#include "Developer/FApplicationDeveloper.h"

#include "Components/MComponentRegistry.h"
#include "Developer/OutputLog/MOutputLogTool.h"
#include "Developer/Stats/MStatsTool.h"
#include "Modules/MRegistries.h"

void FApplicationDeveloper::Register(MRegistries& Registries)
{
    MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
    FSubsystemType Tool;
    Tool.Scope = ESubsystemScope::Session;
    Components.RegisterSubsystem<MStatsTool>(Tool);
    Components.RegisterSubsystem<MOutputLogTool>(Tool);
}
