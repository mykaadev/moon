#include "Application/Libraries/LApplicationDeveloperLibrary.h"

#include "Application/ConsoleVariables/Subsystems/SConsoleVariablesToolSubsystem.h"
#include "Application/Insights/Subsystems/SInsightsToolSubsystem.h"
#include "Application/OutputLog/Subsystems/SOutputLogToolSubsystem.h"
#include "Application/Stats/Subsystems/SStatsToolSubsystem.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/Registries/MComponentRegistry.h"

void LApplicationDeveloperLibrary::Register(MRegistries& Registries)
{
    MComponentRegistry& Components = Registries.GetRegistry<MComponentRegistry>();
    FSubsystemType Tool;
    Tool.Scope = ESubsystemScope::Session;
    Components.RegisterSubsystem<SOutputLogToolSubsystem>(Tool);
    Components.RegisterSubsystem<SConsoleVariablesToolSubsystem>(Tool);

    // These run once the game updated: the stats corner is drawn over it
    Tool.Phase = EFramePhase::AfterWorld;
    Components.RegisterSubsystem<SStatsToolSubsystem>(Tool);
    Components.RegisterSubsystem<SInsightsToolSubsystem>(Tool);
}
