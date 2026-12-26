#include "Input/InputMonitor/Subsystems/SInputMonitorToolSubsystem.h"

#include "Input/InputMonitor/Libraries/LInputMonitorLibrary.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Input/Types/FInputPanels.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelGroups.h"
#include "World/Objects/MSession.h"

SInputMonitorToolSubsystem::SInputMonitorToolSubsystem()
    : Panel(*this)
{
}

void SInputMonitorToolSubsystem::Initialize(MSession& Session)
{
    // A tool session without the input or the panels keeps no events and draws nothing
    SInputSubsystem* const SessionInput = Session.FindSubsystem<SInputSubsystem>();
    MUIPanelRegistry* const SessionPanels = Session.FindSubsystem<MUIPanelRegistry>();
    if (SessionInput == nullptr || SessionPanels == nullptr)
    {
        return;
    }
    Input = SessionInput;
    Panels = SessionPanels;
    FUIPanelDesc Desc = FUIPanelDesc(FInputPanels::Monitor, "Input Monitor");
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

void SInputMonitorToolSubsystem::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FInputPanels::Monitor);
        Panels = nullptr;
    }
    Input = nullptr;
}

void SInputMonitorToolSubsystem::OnFrame([[maybe_unused]] float DeltaTime)
{
    if (Panels != nullptr)
    {
        LInputMonitorLibrary::Update(Data, *Input);
    }
}
