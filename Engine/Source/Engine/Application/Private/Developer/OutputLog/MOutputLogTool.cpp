#include "Developer/OutputLog/MOutputLogTool.h"

#include "Application/FApplicationPanels.h"
#include "Developer/FApplicationDeveloper.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/MUIPanelRegistry.h"

MOutputLogTool::MOutputLogTool()
    : Panel(*this)
{
}

MOutputLogTool::~MOutputLogTool()
{
    Deinitialize();
}

void MOutputLogTool::Initialize(MSession& Session)
{
    Panels = FApplicationDeveloper::FindPanels(Session);
    if (Panels == nullptr)
    {
        return;
    }
    History = MakeUnique<MLogHistory>();
    Panels->Register({
        .Id = FApplicationPanels::Output,
        .Title = "Output Log",
        .Group = FUIPanelGroups::Debug,
        .bMainSection = true,
        .MenuOrder = 40,
        .Icon = EUIIcon::Terminal,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = true,
        .Draw = [this]()
    {
        Panel.Draw();
    },
    });
}

void MOutputLogTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::Output);
        Panels = nullptr;
    }
    History.Reset();
}
