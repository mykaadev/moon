#include "Developer/Insights/MInsightsTool.h"

#include "Application/Data/FApplicationDesc.h"
#include "Application/Data/FApplicationPanels.h"
#include "Application/MFrameClock.h"
#include "Console/MConsole.h"
#include "Developer/Insights/Library/FInsights.h"
#include "Developer/Insights/Library/FInsightsLink.h"
#include "Developer/Insights/UI/SInsights.h"
#include "Jobs/MJobSystem.h"
#include "Platform/MWindow.h"
#include "UI/Data/FUIPanelGroups.h"
#include "UI/MUIContext.h"
#include "UI/MUIPanelRegistry.h"
#include "UI/Widgets/SUI.h"
#include "World/MSession.h"

static constexpr FLogCategory LogInsights = FLogCategory("Insights");

void MInsightsTool::Initialize(MSession& Session)
{
    // Only a program that shows the developer tools has the panels, and it has the rest too
    Panels = Session.FindSubsystem<MUIPanelRegistry>();
    if (Panels == nullptr)
    {
        return;
    }
    UI = &Session.GetSubsystem<MUIContext>();
    Console = &Session.GetSubsystem<MConsole>();
    Jobs = &Session.GetSubsystem<MJobSystem>();
    Clock = &Session.GetSubsystem<const MFrameClock>();
    FUIPanelDesc Insights(FApplicationPanels::Insights, "Insights");
    Insights.Group = FUIPanelGroups::Debug;
    Insights.MenuOrder = 20;
    Insights.Icon = EUIIcon::History;
    Insights.DefaultDock = EUIDock::Bottom;
    Insights.DefaultSize = FVector2(1100.0f, 560.0f);
    Insights.bOpenByDefault = false;
    Insights.Draw = [this, &Window = Session.GetSubsystem<MWindow>()]()
    {
        SInsights::Draw(Data, Window, Clock->GetRunSeconds());
    };
    Panels->Register(MoveTemp(Insights));
    RegisterCommands();

    const FApplicationDesc& Program = Session.GetSubsystem<const FApplicationDesc>();
    const TResult<FString> LiveDirectory = FInsightsLink::GetLiveDirectory();
    FInsightsLink::Start(Data, Program.Title, LiveDirectory.IsOk() ? FStringView(*LiveDirectory) : FStringView());
    if (const TOptional<FString> Trace = Program.CommandLine.GetValue("Trace"))
    {
        bFocusPanel = true;
        if (const TResult<void> Opened = FInsights::OpenTrace(Data, Trace.GetValue()); Opened.IsError())
        {
            FLog::Error(LogInsights, "{}", Opened.GetError().Message);
        }
    }
}

void MInsightsTool::Deinitialize()
{
    if (Panels == nullptr)
    {
        return;
    }
    Panels->Unregister(FApplicationPanels::Insights);
    Panels = nullptr;
    for (const FStringView Name : CommandNames)
    {
        Console->UnregisterCommand(Name);
    }
    FInsightsLink::Stop(Data, *Jobs);
}

void MInsightsTool::OnFrame(float)
{
    if (Panels == nullptr)
    {
        return;
    }
    if (bFocusPanel)
    {
        UI->FocusPanel(FApplicationPanels::Insights);
        bFocusPanel = false;
    }
    if (const TOptional<FString> Error = FInsights::Update(Data, *Jobs, Clock->GetRunSeconds()))
    {
        SUI::Notify(EUINotify::Error, Error.GetValue());
    }
}

void MInsightsTool::RegisterCommands()
{
    FConsoleCommandDesc SaveCommand;
    SaveCommand.Name = FString(CommandNames[0]);
    SaveCommand.Description = "Save the frames Insights shows as an .mtrace file in the traces folder";
    SaveCommand.Run = [this](MConsole& Out, TArrayView<const FString>)
    {
        Out.PrintResult(FInsights::SaveTrace(Data), "Saved");
    };
    Console->RegisterCommand(MoveTemp(SaveCommand));

    FConsoleCommandDesc OpenCommand;
    OpenCommand.Name = FString(CommandNames[1]);
    OpenCommand.Arguments = "<file>";
    OpenCommand.Description = "Show a saved trace in Insights: a path, or a name in the traces folder";
    OpenCommand.Run = [this](MConsole& Out, TArrayView<const FString> Arguments)
    {
        if (Arguments.IsEmpty())
        {
            Out.Print("trace.open needs a file, such as Frames-1-600.mtrace", EConsoleTone::Error);
            return;
        }
        Out.PrintResult(FInsights::OpenTrace(Data, Arguments[0]), FString::Format("Showing {}", Arguments[0]));
        UI->FocusPanel(FApplicationPanels::Insights);
    };
    Console->RegisterCommand(MoveTemp(OpenCommand));

    FConsoleCommandDesc ExportCommand;
    ExportCommand.Name = FString(CommandNames[2]);
    ExportCommand.Description = "Write the frames Insights shows as a Chrome trace JSON file, for chrome://tracing and Perfetto";
    ExportCommand.Run = [this](MConsole& Out, TArrayView<const FString>)
    {
        Out.PrintResult(FInsights::ExportTrace(Data), "Exported");
    };
    Console->RegisterCommand(MoveTemp(ExportCommand));

    FConsoleCommandDesc LiveCommand;
    LiveCommand.Name = FString(CommandNames[3]);
    LiveCommand.Description = "Show this program's trace in Insights again";
    LiveCommand.Run = [this](MConsole&, TArrayView<const FString>)
    {
        FInsights::ShowLiveTrace(Data);
    };
    Console->RegisterCommand(MoveTemp(LiveCommand));
}
