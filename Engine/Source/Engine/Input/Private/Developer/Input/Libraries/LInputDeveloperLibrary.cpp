#include "Input/Libraries/LInputDeveloperLibrary.h"

#include "Core/Modules/Objects/MRegistries.h"
#include "Input/InputMonitor/Subsystems/SInputMonitorToolSubsystem.h"
#include "World/Registries/MComponentRegistry.h"

void LInputDeveloperLibrary::Register(MRegistries& Registries)
{
    // After the world, so the monitor sees the actions of the whole frame
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::AfterWorld;
    Registries.GetRegistry<MComponentRegistry>().RegisterSubsystem<SInputMonitorToolSubsystem>(Type);
}
