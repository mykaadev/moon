#include "Application/Insights/Subsystems/SInsightsToolSubsystem.h"

#include "Application/Insights/Libraries/LInsightsLibrary.h"
#include "Application/Insights/Libraries/LInsightsLinkLibrary.h"
#include "Application/Insights/Widgets/WInsightsWidget.h"
#include "Application/Objects/MFrameClock.h"
#include "Application/Types/FApplicationDesc.h"
#include "Application/Types/FApplicationPanels.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelGroups.h"
#include "World/Objects/MSession.h"

static constexpr FLogCategory LogInsights = FLogCategory("Insights");

void SInsightsToolSubsystem::Initialize(MSession& Session)
{
    // Only a program that shows the developer tools has the panels, and it has the rest too
    Panels = Session.FindSubsystem<MUIPanelRegistry>();
    if (Panels == nullptr)
    {
        return;
    }
    UI = &Session.GetSubsystem<MUIContext>();
    Commands = &Session.GetSubsystem<MCommandRegistry>();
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
        WInsightsWidget::Draw(Data, Window, Clock->GetRunSeconds());
    };
    Panels->Register(MoveTemp(Insights));
    RegisterCommands();

    const FApplicationDesc& Program = Session.GetSubsystem<const FApplicationDesc>();
    const TResult<FString> LiveDirectory = LInsightsLinkLibrary::GetLiveDirectory();
    LInsightsLinkLibrary::Start(Data, Program.Title, LiveDirectory.IsOk() ? FStringView(*LiveDirectory) : FStringView());
    if (const TOptional<FString> Trace = Program.CommandLine.GetValue("Trace"))
    {
        bFocusPanel = true;
        if (const TResult<void> Opened = LInsightsLibrary::OpenTrace(Data, Trace.GetValue()); Opened.IsError())
        {
            LLogLibrary::Error(LogInsights, "{}", Opened.GetError().Message);
        }
    }
}

void SInsightsToolSubsystem::Deinitialize()
{
    if (Panels == nullptr)
    {
        return;
    }
    Panels->Unregister(FApplicationPanels::Insights);
    Panels = nullptr;
    for (const FStringView Name : CommandNames)
    {
        Commands->Unregister(Name);
    }
    LInsightsLinkLibrary::Stop(Data, *Jobs);
}

void SInsightsToolSubsystem::OnFrame(float)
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
    if (const TOptional<FString> Error = LInsightsLibrary::Update(Data, *Jobs, Clock->GetRunSeconds()))
    {
        LUILibrary::Notify(EUINotify::Error, Error.GetValue());
    }
}

void SInsightsToolSubsystem::RegisterCommands()
{
    // What a file function says: Text with the path that it gives, or its error
    const auto Say = [](FStringView Text, const TResult<FString>& Path)
    {
        return Path.IsOk() ? TResult<FCommandResult>(FCommandResult(FString::Format("{} {}", Text, *Path))) : TResult<FCommandResult>(Path.GetError());
    };
    FCommandDesc SaveCommand(CommandNames[0], "Save Trace");
    SaveCommand.Category = "Insights";
    SaveCommand.Description = "Saves the frames that Insights shows as an .mtrace file in the traces folder.";
    SaveCommand.Run = [this, Say](const FCommandArguments&) { return Say("Saved", LInsightsLibrary::SaveTrace(Data)); };
    Commands->Register(MoveTemp(SaveCommand));

    FCommandDesc OpenCommand(CommandNames[1], "Open Trace");
    OpenCommand.Category = "Insights";
    OpenCommand.Description = "Shows a saved trace in Insights.";
    OpenCommand.Inputs = {FCommandInput::MakeRequired("file", "path", "A path, or a name in the traces folder, such as Frames-1-600.mtrace")};
    OpenCommand.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString& File = Arguments.GetArgument("file");
        ENGINE_RETURN_IF_ERROR(LInsightsLibrary::OpenTrace(Data, File));
        UI->FocusPanel(FApplicationPanels::Insights);
        return FCommandResult(FString::Format("Showing {}.", File));
    };
    Commands->Register(MoveTemp(OpenCommand));

    FCommandDesc ExportCommand(CommandNames[2], "Export Trace");
    ExportCommand.Category = "Insights";
    ExportCommand.Description = "Writes the frames that Insights shows as a Chrome trace JSON file, for chrome://tracing and Perfetto.";
    ExportCommand.Run = [this, Say](const FCommandArguments&) { return Say("Exported", LInsightsLibrary::ExportTrace(Data)); };
    Commands->Register(MoveTemp(ExportCommand));

    FCommandDesc LiveCommand(CommandNames[3], "Show Live Trace");
    LiveCommand.Category = "Insights";
    LiveCommand.Description = "Shows this program's trace in Insights again.";
    LiveCommand.Run = [this](const FCommandArguments&)
    {
        LInsightsLibrary::ShowLiveTrace(Data);
        return FCommandResult();
    };
    Commands->Register(MoveTemp(LiveCommand));
}
