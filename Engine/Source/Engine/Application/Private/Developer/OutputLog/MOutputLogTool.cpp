#include "Developer/OutputLog/MOutputLogTool.h"

#include "Application/Data/FApplicationPanels.h"
#include "Developer/OutputLog/Library/FOutputLog.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

MOutputLogTool::MOutputLogTool()
    : Panel(*this)
{
}

void MOutputLogTool::Initialize(MSession& Session)
{
    // A session without the panels, such as a tool's, keeps no lines
    Panels = Session.FindSubsystem<MUIPanelRegistry>();
    if (Panels == nullptr)
    {
        return;
    }
    FLog::AddListener(*this);
    FUIPanelDesc OutputLog(FApplicationPanels::Output, "Output Log");
    OutputLog.Group = FUIPanelGroups::Debug;
    OutputLog.bMainSection = true;
    OutputLog.MenuOrder = 40;
    OutputLog.Icon = EUIIcon::Terminal;
    OutputLog.DefaultDock = EUIDock::Bottom;
    OutputLog.bOpenByDefault = true;
    OutputLog.Draw = [this]()
    {
        Panel.Draw();
    };
    Panels->Register(MoveTemp(OutputLog));
}

void MOutputLogTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::Output);
        Panels = nullptr;
        FLog::RemoveListener(*this);
    }
}

void MOutputLogTool::OnLogLine(const FLogLine& Line)
{
    const MScopeLock Lock(Mutex);
    FOutputLog::AddLine(Data, Line);
}

FOutputLogView MOutputLogTool::GetLog() const
{
    const MScopeLock Lock(Mutex);
    return FOutputLog::GetLog(Data);
}

void MOutputLogTool::Clear()
{
    const MScopeLock Lock(Mutex);
    FOutputLog::Clear(Data);
}
