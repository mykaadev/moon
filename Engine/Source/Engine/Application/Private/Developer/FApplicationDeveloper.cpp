#include "Developer/FApplicationDeveloper.h"

#include "Application/MApplication.h"
#include "Components/MComponentRegistry.h"
#include "Developer/OutputLog/MOutputLogTool.h"
#include "Developer/Stats/MStatsTool.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

void FApplicationDeveloper::Register(MRegistries& Registries)
{
    MComponentRegistry& Components = Registries.Get<MComponentRegistry>();
    Components.RegisterSubsystem<MStatsTool>({.Scope = ESubsystemScope::Session});
    Components.RegisterSubsystem<MOutputLogTool>({.Scope = ESubsystemScope::Session});
}

MUIPanelRegistry* FApplicationDeveloper::FindPanels(MSession& Session)
{
    // Tool sessions have no application, and the Launcher turns the developer tools off
    const MApplication* const Application = Session.Find<MApplication>();
    if (Application == nullptr || Application->GetDeveloperTools() == EDeveloperTools::None)
    {
        return nullptr;
    }
    return Session.Find<MUIPanelRegistry>();
}
