#include "Developer/Stats/MStatsTool.h"

#include "Application/Data/FApplicationPanels.h"
#include "Application/MFrameClock.h"
#include "Console/MConsole.h"
#include "Developer/Stats/Library/FStats.h"
#include "Developer/Stats/UI/SStatsCorner.h"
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
    // A session without one of these, such as a tool's, draws nothing
    MUIPanelRegistry* const SessionPanels = Session.FindSubsystem<MUIPanelRegistry>();
    Clock = Session.FindSubsystem<const MFrameClock>();
    Settings = Session.FindSubsystem<const MSettings>();
    Renderer = Session.FindSubsystem<const MRenderer>();
    Console = Session.FindSubsystem<MConsole>();
    if (SessionPanels == nullptr || Clock == nullptr || Settings == nullptr || Renderer == nullptr || Console == nullptr)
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
    RegisterCommands();
}

void MStatsTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::Stats);
        Console->UnregisterCommand("stat fps");
        Console->UnregisterCommand("stat unit");
        Console->UnregisterCommand("stat none");
        Panels = nullptr;
    }
    Clock = nullptr;
    Settings = nullptr;
    Renderer = nullptr;
    Console = nullptr;
}

void MStatsTool::OnFrame(float)
{
    if (Panels != nullptr && (Corner.bFrameRate || Corner.bFrameTimes))
    {
        const TArray<FString> Lines = FStats::GetCornerLines(Corner, *Clock, *Settings);
        SStatsCorner::Draw(Lines);
    }
}

void MStatsTool::RegisterCommands()
{
    FConsoleCommandDesc FrameRate;
    FrameRate.Name = "stat fps";
    FrameRate.Description = "Show or hide the frame rate";
    FrameRate.Run = [this](MConsole&, TArrayView<const FString>)
    {
        Corner.bFrameRate = !Corner.bFrameRate;
    };
    Console->RegisterCommand(MoveTemp(FrameRate));

    FConsoleCommandDesc FrameTimes;
    FrameTimes.Name = "stat unit";
    FrameTimes.Description = "Show or hide the frame, game, render and UI times";
    FrameTimes.Run = [this](MConsole&, TArrayView<const FString>)
    {
        Corner.bFrameTimes = !Corner.bFrameTimes;
    };
    Console->RegisterCommand(MoveTemp(FrameTimes));

    FConsoleCommandDesc HideStats;
    HideStats.Name = "stat none";
    HideStats.Description = "Hide the stats";
    HideStats.Run = [this](MConsole&, TArrayView<const FString>)
    {
        Corner = FStatsCorner();
    };
    Console->RegisterCommand(MoveTemp(HideStats));
}
