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

FOutputLogView MOutputLogTool::GetLog(int32 First, int32 Count) const
{
    const MScopeLock Lock(Mutex);
    return FOutputLog::GetLog(Data, First, Count);
}

FString MOutputLogTool::GetCountText() const
{
    const MScopeLock Lock(Mutex);
    return FOutputLog::GetCountText(Data);
}

void MOutputLogTool::SetFilter(FStringView Filter)
{
    const MScopeLock Lock(Mutex);
    FOutputLog::SetFilter(Data, Filter);
}

void MOutputLogTool::SetLevel(int32 Level)
{
    const MScopeLock Lock(Mutex);
    FOutputLog::SetLevel(Data, Level);
}

void MOutputLogTool::Clear()
{
    const MScopeLock Lock(Mutex);
    FOutputLog::Clear(Data);
}
