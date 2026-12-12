#include "Components/MComponentRegistry.h"
#include "Developer/FInputDeveloper.h"
#include "Developer/InputMonitor/Library/FInputMonitor.h"
#include "Developer/InputMonitor/MInputMonitorTool.h"
#include "Input/Data/FInputPanels.h"
#include "Input/MInput.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

// Shipping builds leave the developer tools out
#if !ENGINE_BUILD_SHIPPING

TEST_CASE("The Input Monitor registers as a session subsystem")
{
    MRegistries Registries;
    MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
    FInputDeveloper::Register(Registries);
    CHECK(Types.FindSubsystemType(&SubsystemTypeKey<MInputMonitorTool>) != nullptr);
}

TEST_CASE("A session with the input and the panels gets the Input Monitor until it stops")
{
    MRegistries Registries;
    MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
    MUIPanelRegistry& Panels = Registries.Add<MUIPanelRegistry>();
    FInputDeveloper::Register(Registries);

    MSession Session;
    Session.AddSubsystem<MInput>(EFramePhase::BeginFrame);
    Session.Seed(Panels);
    Session.Start(Types);
    CHECK(Panels.Find(FInputPanels::Monitor) != nullptr);
    Session.Stop();
    CHECK(Panels.Find(FInputPanels::Monitor) == nullptr);
}

TEST_CASE("A session without the panels gets no Input Monitor")
{
    MRegistries Registries;
    MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
    MUIPanelRegistry& Panels = Registries.Add<MUIPanelRegistry>();
    FInputDeveloper::Register(Registries);

    MSession Session;
    Session.AddSubsystem<MInput>(EFramePhase::BeginFrame);
    Session.Start(Types);
    CHECK(Panels.Find(FInputPanels::Monitor) == nullptr);
    Session.Stop();
}

TEST_CASE("The Input Monitor keeps only the newest events")
{
    MInput Input;
    FInputMonitorData Data;
    for (int32 Index = 0; Index < FInputMonitorData::MaxEvents + 10; ++Index)
    {
        Data.Events.Add({});
    }
    FInputMonitor::Update(Data, Input);
    CHECK(Data.Events.Num() == FInputMonitorData::MaxEvents);
}

#endif
