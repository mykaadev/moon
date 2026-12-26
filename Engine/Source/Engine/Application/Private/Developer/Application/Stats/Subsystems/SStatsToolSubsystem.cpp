#include "Application/Stats/Subsystems/SStatsToolSubsystem.h"

#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MFrameClock.h"
#include "Application/Stats/Libraries/LStatsLibrary.h"
#include "Application/Stats/Widgets/WStatsCornerWidget.h"
#include "Application/Types/FApplicationPanels.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Objects/MRenderer.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelGroups.h"
#include "World/Objects/MSession.h"

SStatsToolSubsystem::SStatsToolSubsystem()
    : Panel(*this)
{
}

void SStatsToolSubsystem::Initialize(MSession& Session)
{
    // A session without one of these, such as a tool's, draws nothing
    MUIPanelRegistry* const SessionPanels = Session.FindSubsystem<MUIPanelRegistry>();
    Clock = Session.FindSubsystem<const MFrameClock>();
    Settings = Session.FindSubsystem<const MSettingRegistry>();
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

void SStatsToolSubsystem::Deinitialize()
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

void SStatsToolSubsystem::OnFrame(float)
{
    if (Panels != nullptr && (Corner.bFrameRate || Corner.bFrameTimes))
    {
        const TArray<FString> Lines = LStatsLibrary::GetCornerLines(Corner, *Clock, *Settings);
        WStatsCornerWidget::Draw(Lines);
    }
}

void SStatsToolSubsystem::RegisterCommands()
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
