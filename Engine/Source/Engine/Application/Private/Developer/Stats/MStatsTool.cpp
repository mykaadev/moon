#include "Developer/Stats/MStatsTool.h"

#include "Application/FApplicationPanels.h"
#include "Application/MApplication.h"
#include "Developer/FApplicationDeveloper.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

MStatsTool::~MStatsTool()
{
    Deinitialize();
}

void MStatsTool::Initialize(MSession& Session)
{
    Panels = FApplicationDeveloper::FindPanels(Session);
    if (Panels == nullptr)
    {
        return;
    }
    Panel = MakeUnique<SStatsPanel>(*Session.Find<MApplication>());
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
        Panel->Draw();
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
    Panel.Reset();
}
