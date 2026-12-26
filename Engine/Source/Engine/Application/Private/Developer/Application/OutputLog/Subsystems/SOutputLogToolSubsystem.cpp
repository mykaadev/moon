#include "Application/OutputLog/Subsystems/SOutputLogToolSubsystem.h"

#include "Application/OutputLog/Libraries/LOutputLogLibrary.h"
#include "Application/Types/FApplicationPanels.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelGroups.h"
#include "World/Objects/MSession.h"

SOutputLogToolSubsystem::SOutputLogToolSubsystem()
    : Panel(*this)
{
}

void SOutputLogToolSubsystem::Initialize(MSession& Session)
{
    // A session without the panels, such as a tool's, keeps no lines
    Panels = Session.FindSubsystem<MUIPanelRegistry>();
    if (Panels == nullptr)
    {
        return;
    }
    LLogLibrary::AddListener(*this);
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
    Commands = Session.FindSubsystem<MCommandRegistry>();
    if (Commands != nullptr)
    {
        RegisterCommands();
    }
}

void SOutputLogToolSubsystem::RegisterCommands()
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
    List.Run = [this](const FCommandArguments& Arguments)
    {
        return ListLines(Arguments);
    };
    Commands->Register(MoveTemp(List));
}

TResult<FCommandResult> SOutputLogToolSubsystem::ListLines(const FCommandArguments& Arguments) const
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
    for (const FLogLine& Line : LOutputLogLibrary::FindLines(Data, static_cast<uint64>(Since.GetValue()), Least))
    {
        const FStringView Shown = Line.Level == ELogLevel::Error ? "error" : (Line.Level == ELogLevel::Warning ? "warning" : "info");
        Table.Rows.Add({FString::Format("{}", Line.Number), FString(Shown), Line.Category, Line.Message});
    }
    return Result;
}

void SOutputLogToolSubsystem::Deinitialize()
{
    if (Panels != nullptr)
    {
        Panels->Unregister(FApplicationPanels::Output);
        Panels = nullptr;
        LLogLibrary::RemoveListener(*this);
    }
    if (Commands != nullptr)
    {
        Commands->Unregister("log.list");
        Commands = nullptr;
    }
}

void SOutputLogToolSubsystem::OnLogLine(const FLogLine& Line)
{
    const MScopeLock Lock(Mutex);
    LOutputLogLibrary::AddLine(Data, Line);
}

FOutputLogView SOutputLogToolSubsystem::GetLog(int32 First, int32 Count) const
{
    const MScopeLock Lock(Mutex);
    return LOutputLogLibrary::GetLog(Data, First, Count);
}

FString SOutputLogToolSubsystem::GetCountText() const
{
    const MScopeLock Lock(Mutex);
    return LOutputLogLibrary::GetCountText(Data);
}

void SOutputLogToolSubsystem::SetFilter(FStringView Filter)
{
    const MScopeLock Lock(Mutex);
    LOutputLogLibrary::SetFilter(Data, Filter);
}

void SOutputLogToolSubsystem::SetLevel(int32 Level)
{
    const MScopeLock Lock(Mutex);
    LOutputLogLibrary::SetLevel(Data, Level);
}

void SOutputLogToolSubsystem::Clear()
{
    const MScopeLock Lock(Mutex);
    LOutputLogLibrary::Clear(Data);
}
