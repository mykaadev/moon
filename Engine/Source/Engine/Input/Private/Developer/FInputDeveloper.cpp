#include "Developer/FInputDeveloper.h"

#include "Components/MComponentRegistry.h"
#include "Developer/InputMonitor/MInputMonitorTool.h"
#include "Modules/MRegistries.h"

void FInputDeveloper::Register(MRegistries& Registries)
{
    // After the world, so the monitor sees the actions of the whole frame
    Registries.Get<MComponentRegistry>().RegisterSubsystem<MInputMonitorTool>({.Scope = ESubsystemScope::Session, .Phase = EFramePhase::AfterWorld});
}
