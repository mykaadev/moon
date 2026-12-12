#include "Developer/InputMonitor/MInputMonitorTool.h"

#include "Developer/InputMonitor/Library/FInputMonitor.h"
#include "Input/Data/FInputPanels.h"
#include "Input/MInput.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

MInputMonitorTool::MInputMonitorTool()
    : Panel(*this)
{
}

void MInputMonitorTool::Initialize(MSession& Session)
{
    // A tool session without the input or the panels keeps no events and draws nothing
    MInput* const SessionInput = Session.FindSubsystem<MInput>();
    MUIPanelRegistry* const SessionPanels = Session.FindSubsystem<MUIPanelRegistry>();
    if (SessionInput == nullptr || SessionPanels == nullptr)
    {
        return;
    }
    Input = SessionInput;
    Panels = SessionPanels;
    FUIPanelDesc Desc{};
    Desc.Id = FInputPanels::Monitor;
    Desc.Title = "Input Monitor";
    Desc.Group = FUIPanelGroups::Debug;
    Desc.MenuOrder = 40;
    Desc.Icon = EUIIcon::Play;
    Desc.DefaultDock = EUIDock::Right;
    Desc.bOpenByDefault = false;
    Desc.Draw = [this]()
    {
        Panel.Draw();
    };
    Panels->Register(Desc);
}

void MInputMonitorTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FInputPanels::Monitor);
        Panels = nullptr;
    }
    Input = nullptr;
}

void MInputMonitorTool::OnFrame([[maybe_unused]] float DeltaTime)
{
    if (Panels != nullptr)
    {
        FInputMonitor::Update(Data, *Input);
    }
}
