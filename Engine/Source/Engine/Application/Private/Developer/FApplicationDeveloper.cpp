#include "Developer/FApplicationDeveloper.h"

#include "Components/MComponentRegistry.h"
#include "Developer/OutputLog/MOutputLogTool.h"
#include "Developer/Stats/MStatsTool.h"
#include "Modules/MRegistries.h"

void FApplicationDeveloper::Register(MRegistries& Registries)
{
    MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
    Components.RegisterSubsystem<MStatsTool>({.Scope = ESubsystemScope::Session});
    Components.RegisterSubsystem<MOutputLogTool>({.Scope = ESubsystemScope::Session});
}
