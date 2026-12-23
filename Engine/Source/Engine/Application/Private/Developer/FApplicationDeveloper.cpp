#include "Developer/FApplicationDeveloper.h"

#include "Components/MComponentRegistry.h"
#include "Developer/ConsoleVariables/MConsoleVariablesTool.h"
#include "Developer/Insights/MInsightsTool.h"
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

    // These run once the game updated: the stats corner is drawn over it
    Tool.Phase = EFramePhase::AfterWorld;
    Components.RegisterSubsystem<MStatsTool>(Tool);
    Components.RegisterSubsystem<MInsightsTool>(Tool);
}
