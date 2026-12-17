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
    FUIPanelDesc Stats(FApplicationPanels::Stats, "Stats");
    Stats.Group = FUIPanelGroups::Debug;
    Stats.MenuOrder = 10;
    Stats.Icon = EUIIcon::Info;
    Stats.DefaultDock = EUIDock::Right;
    Stats.bOpenByDefault = true;
    Stats.Draw = [this]()
    {
        Panel.Draw();
    };
    Panels->Register(MoveTemp(Stats));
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
