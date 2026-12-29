#include "Application/Stats/Subsystems/SStatsToolSubsystem.h"

#include "Application/Objects/MFrameClock.h"
#include "Application/Stats/Libraries/LStatsLibrary.h"
#include "Application/Stats/Widgets/WStatsCornerWidget.h"
#include "Application/Types/FApplicationPanels.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Objects/MRenderer.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelGroups.h"
#include "World/Objects/MSession.h"

/** The ids of the commands */
static constexpr FStringView CommandNames[] = {"stat fps", "stat unit", "stat none"};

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
    Commands = Session.FindSubsystem<MCommandRegistry>();
    if (SessionPanels == nullptr || Clock == nullptr || Settings == nullptr || Renderer == nullptr || Commands == nullptr)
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
        for (const FStringView Name : CommandNames)
        {
            Commands->Unregister(Name);
        }
        Panels = nullptr;
    }
    Clock = nullptr;
    Settings = nullptr;
    Renderer = nullptr;
    Commands = nullptr;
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
    const auto Add = [this](FStringView Id, FStringView Title, FStringView Description, const TFunction<void()>& Change)
    {
        FCommandDesc Command(Id, Title);
        Command.Category = "Stats";
        Command.Description = FString(Description);
        Command.Run = [Change](const FCommandArguments&)
        {
            Change();
            return FCommandResult();
        };
        Commands->Register(MoveTemp(Command));
    };
    Add(CommandNames[0], "Show Frame Rate", "Shows or hides the frame rate.", [this]() { Corner.bFrameRate = !Corner.bFrameRate; });
    Add(CommandNames[1], "Show Frame Times", "Shows or hides the frame, game, render and UI times.", [this]() { Corner.bFrameTimes = !Corner.bFrameTimes; });
    Add(CommandNames[2], "Hide Stats", "Hides the stats.", [this]() { Corner = FStatsCorner(); });
}
