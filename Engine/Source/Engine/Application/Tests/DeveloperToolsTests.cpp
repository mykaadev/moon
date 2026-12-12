#include "Application/Data/FApplicationPanels.h"
#include "Components/MComponentRegistry.h"
#include "Developer/FApplicationDeveloper.h"
#include "Developer/OutputLog/Library/FOutputLog.h"
#include "Developer/OutputLog/MOutputLogTool.h"
#include "Developer/Stats/MStatsTool.h"
#include "Modules/MRegistries.h"
#include "UI/MUIPanelRegistry.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

// Shipping builds leave the developer tools out
#if !ENGINE_BUILD_SHIPPING

// The category of the test's log lines
static constexpr FLogCategory LogDeveloperTest{"DeveloperTest"};

// A kept log line of Level in Category
static FLogLine MakeLine(ELogLevel Level, FStringView Category, FStringView Message)
{
    return {.Level = Level, .Category = FString(Category), .Message = FString(Message)};
}

TEST_CASE("The application's developer tools register as session subsystems")
{
    MRegistries Registries;
    MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
    FApplicationDeveloper::Register(Registries);
    CHECK(Types.FindSubsystemType(&SubsystemTypeKey<MStatsTool>) != nullptr);
    CHECK(Types.FindSubsystemType(&SubsystemTypeKey<MOutputLogTool>) != nullptr);
}

TEST_CASE("A session with the panels gets the Output Log until it stops; Stats needs the renderer too")
{
    MRegistries Registries;
    MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
    MUIPanelRegistry& Panels = Registries.Add<MUIPanelRegistry>();
    FApplicationDeveloper::Register(Registries);

    MSession Session;
    Session.Seed(Panels);
    Session.Start(Types);
    FLog::Write(ELogLevel::Info, LogDeveloperTest, "Kept");
    CHECK(Session.Get<MOutputLogTool>().GetLog().Total >= 1);
    CHECK(Panels.Find(FApplicationPanels::Output) != nullptr);
    CHECK(Panels.Find(FApplicationPanels::Stats) == nullptr);
    Session.Stop();
    CHECK(Panels.Find(FApplicationPanels::Output) == nullptr);
}

TEST_CASE("A session without the panels gets no developer panels and keeps no log lines")
{
    MRegistries Registries;
    MComponentRegistry& Types = Registries.Add<MComponentRegistry>();
    FApplicationDeveloper::Register(Registries);

    MSession Session;
    Session.Start(Types);
    FLog::Write(ELogLevel::Info, LogDeveloperTest, "Not kept");
    CHECK(Session.Get<MOutputLogTool>().GetLog().Total == 0);
    Session.Stop();
}

TEST_CASE("The Output Log filters by level and by text in its category or message")
{
    FOutputLogData Data;
    FOutputLog::AddLine(Data, MakeLine(ELogLevel::Info, "Render", "Frame ready"));
    FOutputLog::AddLine(Data, MakeLine(ELogLevel::Warning, "Audio", "Late buffer"));
    FOutputLog::AddLine(Data, MakeLine(ELogLevel::Error, "Asset", "Missing render target"));

    CHECK(FOutputLog::GetLog(Data).Shown.Num() == 3);
    FOutputLog::SetLevel(Data, 1);
    CHECK(FOutputLog::GetLog(Data).Shown.Num() == 2);
    FOutputLog::SetLevel(Data, 2);
    CHECK(FOutputLog::GetLog(Data).Shown.Num() == 1);

    FOutputLog::SetLevel(Data, 0);
    FOutputLog::SetFilter(Data, "RENDER");
    const FOutputLogView View = FOutputLog::GetLog(Data);
    CHECK(View.Total == 3);
    REQUIRE(View.Shown.Num() == 2);
    CHECK(View.Shown[1].Category == "Asset");

    FOutputLog::Clear(Data);
    CHECK(FOutputLog::GetLog(Data).Total == 0);
}

#endif
