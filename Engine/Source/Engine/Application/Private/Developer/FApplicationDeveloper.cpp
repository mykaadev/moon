#include "Developer/FApplicationDeveloper.h"

#include "Components/MComponentRegistry.h"
#include "Developer/ConsoleVariables/MConsoleVariablesTool.h"
#include "Developer/OutputLog/MOutputLogTool.h"
#include "Developer/Stats/MStatsTool.h"
#include "Modules/MRegistries.h"

void FApplicationDeveloper::Register(MRegistries& Registries)
{
    MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
    FSubsystemType Tool;
    Tool.Scope = ESubsystemScope::Session;
    Components.RegisterSubsystem<MOutputLogTool>(Tool);
    Components.RegisterSubsystem<MConsoleVariablesTool>(Tool);

    // The stats corner is drawn over the game, once it updated
    Tool.Phase = EFramePhase::AfterWorld;
    Components.RegisterSubsystem<MStatsTool>(Tool);
}
