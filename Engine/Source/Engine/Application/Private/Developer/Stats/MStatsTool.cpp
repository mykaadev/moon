#include "Developer/Stats/MStatsTool.h"

#include "Application/Data/FApplicationPanels.h"
#include "Application/MFrameClock.h"
#include "Rendering/MRenderer.h"
#include "Settings/MSettings.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

MStatsTool::MStatsTool()
    : Panel(*this)
{
}

void MStatsTool::Initialize(MSession& Session)
{
    // A session without the panels, the clock or the renderer, such as a tool's, draws nothing
    MUIPanelRegistry* const SessionPanels = Session.FindSubsystem<MUIPanelRegistry>();
    Clock = Session.FindSubsystem<const MFrameClock>();
    Settings = Session.FindSubsystem<const MSettings>();
    Renderer = Session.FindSubsystem<const MRenderer>();
    if (SessionPanels == nullptr || Clock == nullptr || Settings == nullptr || Renderer == nullptr)
    {
        Deinitialize();
        return;
    }
    Panels = SessionPanels;
    Panels->Register({
        .Id = FApplicationPanels::Stats,
        .Title = "Stats",
        .Group = FUIPanelGroups::Debug,
        .MenuOrder = 10,
        .Icon = EUIIcon::Info,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        Panel.Draw();
    },
    });
}

void MStatsTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::Stats);
        Panels = nullptr;
    }
    Clock = nullptr;
    Settings = nullptr;
    Renderer = nullptr;
}
