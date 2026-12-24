#include "Developer/OutputLog/MOutputLogTool.h"

#include "Application/Data/FApplicationPanels.h"
#include "Commands/MCommands.h"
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
    Commands = Session.FindSubsystem<MCommands>();
    if (Commands != nullptr)
    {
        RegisterCommands();
    }
}

void MOutputLogTool::RegisterCommands()
{
    FCommandDesc List("log.list", "List Log Lines");
    List.Category = "Log";
    List.Description = "Lists the lines of the Output Log, the newest last. With --since it gives only what came after a line, so a "
        "tool can ask again and again.";
    List.Inputs = {
        FCommandInput::MakeOptional("since", "number", "Only the lines after the one with this number"),
        FCommandInput::MakeOptional("level", "info | warning | error", "Only lines at least this important; left out, all"),
    };
    List.bReadsOnly = true;
    List.bAnswersList = true;
    List.Run = [this](const MCommandArguments& Arguments)
    {
        return ListLines(Arguments);
    };
    Commands->Register(MoveTemp(List));
}

TResult<FCommandResult> MOutputLogTool::ListLines(const MCommandArguments& Arguments) const
{
    const FString Level = Arguments.GetArgumentOr("level", "info");
    if (Level != "info" && Level != "warning" && Level != "error")
    {
        return MakeError("--level takes info, warning or error, not '{}'.", Level);
    }
    const ELogLevel Least = Level == "error" ? ELogLevel::Error : (Level == "warning" ? ELogLevel::Warning : ELogLevel::Verbose);
    const TOptional<int64> Since = Arguments.GetArgumentOr("since", "0").View().ToInt64();
    if (!Since.IsSet() || Since.GetValue() < 0)
    {
        return MakeError("--since takes the number of a line, not '{}'.", Arguments.GetArgument("since"));
    }
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Number", "Level", "Category", "Message"};
    Table.bNewestLast = true;
    const MScopeLock Lock(Mutex);
    for (const FLogLine& Line : FOutputLog::FindLines(Data, static_cast<uint64>(Since.GetValue()), Least))
    {
        const FStringView Shown = Line.Level == ELogLevel::Error ? "error" : (Line.Level == ELogLevel::Warning ? "warning" : "info");
        Table.Rows.Add({FString::Format("{}", Line.Number), FString(Shown), Line.Category, Line.Message});
    }
    return Result;
}

void MOutputLogTool::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::Output);
        Panels = nullptr;
        FLog::RemoveListener(*this);
    }
    if (Commands != nullptr)
    {
        Commands->Unregister("log.list");
        Commands = nullptr;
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
