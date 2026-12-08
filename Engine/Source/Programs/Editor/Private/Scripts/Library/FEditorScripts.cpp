#include "Scripts/Library/FEditorScripts.h"

#include "Application/MApplication.h"
#include "Console/MConsole.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Profiling/Library/FTrace.h"
#include "Tasks/Library/FEditorTasks.h"
#include "ViewportPanel/Library/FViewport.h"
#include "Json/Library/FJsonWriter.h"

static constexpr FLogCategory LogEditorScripts{"EditorScripts"};

/** The frames a line waits for the open documents to load before it runs anyway */
static constexpr int32 MaxLoadFrames = 1200;

void FEditorScripts::Register(MEditor& Editor)
{
    MCommands& Commands = Editor.GetCommands();
    Commands.Register({
        .Id = "script.run",
        .Title = "Run a Command File",
        .Category = "Script",
        .Description = "Runs a text file of console lines, one a frame, each once the scene has loaded. Lines that "
                       "start with # are comments.",
        .Inputs = {{.Name = "file", .Type = "FPath", .bRequired = true}},
        .Run = [&Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        ENGINE_RETURN_IF_ERROR(Start(Editor, *Arguments.Find("file"), false, {}));
        return FCommandResult{.Message = FString::Format("Running '{}'.", *Arguments.Find("file"))};
    },
    });
    Commands.Register({
        .Id = "script.wait",
        .Title = "Wait Frames",
        .Category = "Script",
        .Description = "Makes a running command file wait a number of frames before its next line, such as for an "
                       "effect to settle.",
        .Inputs = {{.Name = "frames", .Type = "int32", .bRequired = true}},
        .Run = [&Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TOptional<int32> Frames = Arguments.Find("frames")->ToInt32();
        if (!Frames.IsSet() || Frames.GetValue() < 0)
        {
            return MakeError("--frames takes a whole number of frames, 0 or more, not '{}'.", *Arguments.Find("frames"));
        }
        Editor.GetScriptData().WaitFrames = Frames.GetValue();
        return FCommandResult{.Message = FString::Format("Waiting {} frames.", Frames.GetValue())};
    },
    });
    Commands.Register({
        .Id = "task.wait",
        .Title = "Wait for Background Tasks",
        .Category = "Script",
        .Description = "Makes a running command file wait until every background task, such as a build, has ended.",
        .Run = [&Editor](const MCommandArguments&) -> TResult<FCommandResult>
    {
        Editor.GetScriptData().bWaitForTasks = true;
        return FCommandResult{.Message = FString::Format("Waiting for {}.",
                                  FString::FormatCount(FEditorTasks::GetTasks(Editor.GetTaskData()).Num(), "background task", "background tasks"))};
    },
    });
    Commands.Register({
        .Id = "capture.screenshot",
        .Title = "Capture Screenshot",
        .Category = "Play",
        .Description = "Saves a picture of the viewport, of another panel, or of the whole window with --panel=window, "
                       "to a PNG file; left out, the file goes in the user's Screenshots folder.",
        .Shortcut = "F9",
        .Inputs =
            {
                {.Name = "file", .Type = "FPath", .Description = "left out: Screenshots/<Project> <time>.png"},
                {.Name = "panel", .Type = "panel id | window", .Description = "left out: the viewport"},
            },
        .Run = [&Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString* const File = Arguments.Find("file");
        const FString* const Panel = Arguments.Find("panel");
        const FStringView PanelId = Panel == nullptr ? FViewport::PanelId : Panel->View();
        if (File != nullptr)
        {
            return SavePicture(Editor, *File, PanelId == "window" ? FStringView() : PanelId);
        }
        const TResult<FString> Path = MakePicturePath(Editor);
        ENGINE_RETURN_IF_ERROR(Path);
        return SavePicture(Editor, Path.GetValue(), PanelId == "window" ? FStringView() : PanelId);
    },
    });
}

TResult<void> FEditorScripts::Start(MEditor& Editor, FStringView Path, bool bExitWhenDone, FStringView ReportPath)
{
    FEditorScriptData& Data = Editor.GetScriptData();
    if (Data.bRunning)
    {
        return MakeError("'{}' runs already: wait for it to end before running '{}'.", Data.Path, Path);
    }
    Data = FEditorScriptData{
        .Path = FString(Path),
        .ReportPath = FString(ReportPath),
        .bExitWhenDone = bExitWhenDone,
    };
    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        WriteReport(Data, Text.GetError().Message);
        return Text.GetError();
    }
    Data.Lines = ReadLines(Text.GetValue());
    Data.bRunning = true;
    FLog::Info(LogEditorScripts, "Running {} lines of '{}'.", Data.Lines.Num(), Path);
    return {};
}

void FEditorScripts::Update(MEditor& Editor)
{
    FEditorScriptData& Data = Editor.GetScriptData();
    if (!Data.bRunning)
    {
        return;
    }

    // The last line's pictures are saved at the end of a frame, and its output is read once they are
    if (Data.PicturesLeft > 0)
    {
        return;
    }
    if (Data.bLineOpen)
    {
        CloseLine(Editor);
    }
    if (Data.WaitFrames > 0)
    {
        --Data.WaitFrames;
        return;
    }
    if (Data.bWaitForTasks)
    {
        if (!FEditorTasks::GetTasks(Editor.GetTaskData()).IsEmpty())
        {
            return;
        }
        Data.bWaitForTasks = false;
    }
    if (Data.NextLine >= Data.Lines.Num())
    {
        Finish(Editor);
        return;
    }

    // Each line runs on a scene that is all there, as a person sees it
    if (Editor.GetApplication().IsLoading() && Data.LoadFrames < MaxLoadFrames)
    {
        ++Data.LoadFrames;
        return;
    }
    if (Data.LoadFrames >= MaxLoadFrames)
    {
        FLog::Warning(LogEditorScripts, "Line {} of '{}' runs while the scene still loads, after {} frames.",
            Data.NextLine + 1, Data.Path, Data.LoadFrames);
    }
    Data.LoadFrames = 0;

    const FString& Line = Data.Lines[Data.NextLine];
    ++Data.NextLine;
    MConsole& Console = Editor.GetApplication().GetConsole();
    Data.ConsolePrintStart = Console.GetPrintCount();
    Data.Records.Add({
        .Time = static_cast<double>(FTrace::Now()) * 1.0e-9,
        .Source = EChangeSource::Tool,
        .Line = Line,
    });
    Data.bLineOpen = true;
    Console.Execute(Line);
}

bool FEditorScripts::IsRunning(const MEditor& Editor)
{
    return Editor.GetScriptData().bRunning;
}

TArray<FString> FEditorScripts::ReadLines(FStringView Text)
{
    TArray<FString> Lines;
    for (const FString& Line : FString(Text).Split("\n"))
    {
        const FString Trimmed = Line.TrimStartAndEnd();
        if (!Trimmed.IsEmpty() && !Trimmed.StartsWith("#"))
        {
            Lines.Add(Trimmed);
        }
    }
    return Lines;
}

TResult<FCommandResult> FEditorScripts::SavePicture(MEditor& Editor, FStringView Path, FStringView PanelId)
{
    MApplication& Application = Editor.GetApplication();
    FEditorScriptData& Data = Editor.GetScriptData();
    const FString Saved = FString(Path);
    ++Data.PicturesLeft;
    Application.SavePicture(Path, PanelId, [&Application, &Data, Saved](TResult<void> Result)
    {
        Data.PicturesLeft = FMath::Max(Data.PicturesLeft - 1, 0);
        if (Result.IsOk())
        {
            Data.Pictures.Add(Saved);
        }
        Application.GetConsole().PrintResult(Result, FString::Format("Saved a picture to '{}'.", Saved));
    });
    return FCommandResult{.Message = FString::Format("Saving a picture to '{}'.", Path)};
}

void FEditorScripts::CloseLine(MEditor& Editor)
{
    FEditorScriptData& Data = Editor.GetScriptData();
    const MConsole& Console = Editor.GetApplication().GetConsole();
    const TArray<FConsoleLine>& Lines = Console.GetLines();
    const int32 Printed = static_cast<int32>(
        FMath::Min(Console.GetPrintCount() - Data.ConsolePrintStart, static_cast<uint64>(Lines.Num())));

    // The output of the line, without the line itself, which the console prints as typed
    FCommandRecord& Record = Data.Records.Last();
    TArray<FString> Output;
    for (int32 Index = Lines.Num() - Printed; Index < Lines.Num(); ++Index)
    {
        if (Lines[Index].Tone == EConsoleTone::Input)
        {
            continue;
        }
        Output.Add(Lines[Index].Text);
        if (Lines[Index].Tone == EConsoleTone::Error)
        {
            Record.bSucceeded = false;
        }
    }
    Record.Result = FString::Join(Output, " ");
    Data.bLineOpen = false;
    if (!Record.bSucceeded)
    {
        FLog::Error(LogEditorScripts, "'{}' failed: {}", Record.Line, Record.Result);
    }
}

void FEditorScripts::Finish(MEditor& Editor)
{
    FEditorScriptData& Data = Editor.GetScriptData();
    Data.bRunning = false;
    int32 Failed = 0;
    for (const FCommandRecord& Record : Data.Records)
    {
        Failed += Record.bSucceeded ? 0 : 1;
    }
    const FString Summary = FString::Format("Ran {} of '{}': {} failed.",
        FString::FormatCount(Data.Records.Num(), "line", "lines"), Data.Path, Failed);
    Editor.GetApplication().GetConsole().Print(Summary, Failed > 0 ? EConsoleTone::Error : EConsoleTone::Success);
    if (Failed > 0)
    {
        FLog::Error(LogEditorScripts, "{}", Summary);
    }
    else
    {
        FLog::Info(LogEditorScripts, "{}", Summary);
    }
    WriteReport(Data, {});
    if (Data.bExitWhenDone)
    {
        Editor.GetApplication().RequestExit(Failed > 0 ? 1 : 0);
    }
}

FString FEditorScripts::MakeReport(const FEditorScriptData& Data, FStringView Error)
{
    bool bSucceeded = Error.IsEmpty();
    TArray<FString> Lines;
    for (const FCommandRecord& Record : Data.Records)
    {
        bSucceeded = bSucceeded && Record.bSucceeded;
        const FJsonField Line[] = {
            {"line", FJsonWriter::String(Record.Line)},
            {"ok", FJsonWriter::Bool(Record.bSucceeded)},
            {"message", FJsonWriter::String(Record.Result)},
        };
        Lines.Add(FJsonWriter::Object(Line));
    }
    TArray<FString> Pictures;
    for (const FString& Picture : Data.Pictures)
    {
        Pictures.Add(FJsonWriter::String(Picture));
    }
    const FJsonField Report[] = {
        {"file", FJsonWriter::String(Data.Path)},
        {"ok", FJsonWriter::Bool(bSucceeded)},
        {"lines", FJsonWriter::Array(Lines)},
        {"pictures", FJsonWriter::Array(Pictures)},
        {"error", Error.IsEmpty() ? FJsonWriter::Null() : FJsonWriter::String(Error)},
    };
    return FJsonWriter::Object(Report);
}

void FEditorScripts::WriteReport(const FEditorScriptData& Data, FStringView Error)
{
    if (Data.ReportPath.IsEmpty())
    {
        return;
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(Data.ReportPath, MakeReport(Data, Error) + "\n");
        Written.IsError())
    {
        FLog::Error(LogEditorScripts, "The report of '{}' cannot be written: {}", Data.Path, Written.GetError().Message);
    }
}

TResult<FString> FEditorScripts::MakePicturePath(const MEditor& Editor)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    return FPath::Combine(UserData.GetValue(),
        FString::Format("Screenshots/{} {}.png", Editor.GetProjectName(), FSystem::GetLocalFileStamp()));
}
