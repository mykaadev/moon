#include "ProjectBuild/MProjectBuildTask.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Platform/MProcess.h"
#include "Projects/Library/FProjects.h"

static constexpr FLogCategory LogProjectBuild = FLogCategory("Build");

TArray<FString> MProjectBuildTask::GetBuildArguments(FStringView EngineDirectory, FStringView ProjectDirectory, FStringView Configuration, FStringView GameTarget)
{
#if defined(_WIN32)
    TArray<FString> Arguments = {"cmd.exe", "/c", FPath::Combine(EngineDirectory, "Build.bat")};
#else
    TArray<FString> Arguments = {FPath::Combine(EngineDirectory, "Build.sh")};
#endif
    Arguments.Append({FString(Configuration), "--project", FString(ProjectDirectory)});
    if (!GameTarget.IsEmpty())
    {
        Arguments.Append({"--target", FString(GameTarget)});
    }
    return Arguments;
}

TArray<FString> MProjectBuildTask::GetImportArguments(FStringView ProjectDirectory, FStringView ProjectName, FStringView Configuration)
{
    const FString ExecutableName = FPlatformPaths::GetExecutableFileName(FString::Format("{}CLI", ProjectName));
    return {FPath::Combine(ProjectDirectory, FString::Format("Binaries/{}/{}", Configuration, ExecutableName))};
}

TResult<TUniquePtr<MProjectBuildTask>> MProjectBuildTask::Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, EBuildTarget Target, bool bOnlyTheGame)
{
    const TResult<FProjectDescriptor> Descriptor = FProjects::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Descriptor);

    TUniquePtr<MProjectBuildTask> Task(new MProjectBuildTask());
    Task->ProjectName = Descriptor->Name;
    Task->ProjectDirectory = FPath::GetDirectory(FPath::MakeAbsolute(ProjectFile));
    Task->Configuration = FString(Configuration);
    Task->Target = Target;

    FProcessDesc Build;
    const FString GameTarget = bOnlyTheGame ? FProjects::GetGameTargetName(Task->ProjectName) : FString();
    Build.Arguments = GetBuildArguments(EngineDirectory, Task->ProjectDirectory, Task->Configuration, GameTarget);
    Build.WorkingDirectory = FString(EngineDirectory);

    TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Build);
    ENGINE_RETURN_IF_ERROR(Process);
    Task->BuildProcess = Process.StealValue();
    Task->Status = FString::Format("Building {} ({})...", Task->ProjectName, Task->Configuration);
    Task->AppendLog(FString::Format("> {}\n", FString::Join(Build.Arguments, " ")));
    FLog::Info(LogProjectBuild, "{}", Task->Status);
    return Task;
}

MProjectBuildTask::MProjectBuildTask() = default;

MProjectBuildTask::~MProjectBuildTask() = default;

void MProjectBuildTask::Update()
{
    if (State != EBuildState::Building)
    {
        return;
    }

    if (ImportProcess)
    {
        AppendLog(ImportProcess->ReadOutput());
        const TOptional<int32> ImportExitCode = ImportProcess->GetExitCode();
        if (!ImportExitCode.IsSet())
        {
            return;
        }
        AppendLog(ImportProcess->ReadOutput());
        if (ImportExitCode.GetValue() != 0)
        {
            AppendLog(FString::Format("The import of new content files ended with exit code {}.\n", ImportExitCode.GetValue()));
        }
        ImportProcess.Reset();
        LaunchTarget();
        return;
    }

    AppendLog(BuildProcess->ReadOutput());

    const TOptional<int32> ExitCode = BuildProcess->GetExitCode();
    if (!ExitCode.IsSet())
    {
        return;
    }

    AppendLog(BuildProcess->ReadOutput());
    if (ExitCode.GetValue() != 0)
    {
        Finish(EBuildState::Failed, FString::Format("The build of {} failed with exit code {}. The log below says why.", ProjectName, ExitCode.GetValue()));
    }
    else if (Target == EBuildTarget::None)
    {
        Finish(EBuildState::Succeeded, FString::Format("Built {} ({}).", ProjectName, Configuration));
    }
    else if (Target == EBuildTarget::Game)
    {
        StartImport();
    }
    else
    {
        // The editor imports the new content files itself when it opens the project
        LaunchTarget();
    }
}

TArray<FString> MProjectBuildTask::TakeNewLines()
{
    return TakeWholeLines(Log, TakenLength);
}

TArray<FString> MProjectBuildTask::TakeWholeLines(const FString& Log, int32& Taken)
{
    // Up to the last line break; the rest is a line the build is still writing
    const int32 End = Log.FindLast("\n");
    if (End < Taken)
    {
        return {};
    }
    TArray<FString> Lines = Log.Mid(Taken, End - Taken).Split("\n");
    Taken = End + 1;
    return Lines;
}

void MProjectBuildTask::TrimLog(FString& Log, int32& Taken, int32 MaxLength)
{
    if (Log.Len() <= MaxLength)
    {
        return;
    }
    const int32 Dropped = Log.Len() - MaxLength;
    const bool bCutAtLineStart = Log[Dropped - 1] == '\n';
    Log = Log.Right(MaxLength);
    if (Dropped <= Taken || bCutAtLineStart)
    {
        Taken = FMath::Max(0, Taken - Dropped);
        return;
    }
    // Untaken text was cut inside a line: the rest of that line is a fragment, so reading starts after it
    const int32 LineEnd = Log.Find("\n");
    Taken = LineEnd < 0 ? Log.Len() : LineEnd + 1;
}

float MProjectBuildTask::GetProgress() const
{
    if (State == EBuildState::Succeeded || State == EBuildState::Launched)
    {
        return 1.0f;
    }
    const FBuildSteps Steps = GetSteps();
    return Steps.Total > 0 ? static_cast<float>(Steps.Done) / static_cast<float>(Steps.Total) : 0.0f;
}

FBuildSteps MProjectBuildTask::GetSteps() const
{
    // The newest line that starts with "[step/steps]"
    const FStringView Text = Log.View();
    int32 End = Text.Len();
    while (End > 0)
    {
        int32 Start = End - 1;
        while (Start > 0 && Text[Start - 1] != '\n')
        {
            --Start;
        }
        const FStringView Line = Text.Mid(Start, End - Start);
        const int32 Slash = Line.Find("/");
        const int32 Close = Line.Find("]");
        if (Line.StartsWith("[") && Slash > 0 && Close > Slash)
        {
            const TOptional<int32> Step = Line.Mid(1, Slash - 1).ToInt32();
            const TOptional<int32> Steps = Line.Mid(Slash + 1, Close - Slash - 1).ToInt32();
            if (Step.IsSet() && Steps.IsSet() && Steps.GetValue() > 0)
            {
                FBuildSteps Progress;
                Progress.Done = Step.GetValue();
                Progress.Total = Steps.GetValue();
                return Progress;
            }
        }
        End = Start > 0 ? Start - 1 : 0;
    }
    return {};
}

void MProjectBuildTask::Cancel()
{
    if (State != EBuildState::Building)
    {
        return;
    }
    BuildProcess->Kill();
    if (ImportProcess)
    {
        ImportProcess->Kill();
    }
    Finish(EBuildState::Canceled, FString::Format("Canceled the build of {}.", ProjectName));
}

void MProjectBuildTask::StartImport()
{
    // The game never imports: new content files get their .meta files before it sees the content folder
    FProcessDesc Import;
    Import.Arguments = GetImportArguments(ProjectDirectory, ProjectName, Configuration);
    Import.WorkingDirectory = ProjectDirectory;
    if (!FFileSystem::IsFile(Import.Arguments[0]))
    {
        AppendLog(FString::Format("There is no '{}', so new content files get no .meta files.\n", Import.Arguments[0]));
        LaunchTarget();
        return;
    }

    TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Import);
    if (Process.IsError())
    {
        AppendLog(FString::Format("New content files get no .meta files: {}\n", Process.GetError().Message));
        LaunchTarget();
        return;
    }
    ImportProcess = Process.StealValue();
    Status = FString::Format("Importing new content files of {}...", ProjectName);
    AppendLog(FString::Format("> {}\n", FString::Join(Import.Arguments, " ")));
}

void MProjectBuildTask::LaunchTarget()
{
    const FString BaseName = Target == EBuildTarget::Editor ? FProjects::GetEditorTargetName(ProjectName) : ProjectName;
    const FString ExecutableName = FPlatformPaths::GetExecutableFileName(BaseName);
    const FString Executable = FPath::Combine(ProjectDirectory, FString::Format("Binaries/{}/{}", Configuration, ExecutableName));
    if (!FFileSystem::IsFile(Executable))
    {
        Finish(EBuildState::Failed, FString::Format("The build finished, but '{}' does not exist.", Executable));
        return;
    }

    FProcessDesc Program;
    Program.Arguments = {Executable};
    Program.Arguments.Append(LaunchArguments);
    Program.WorkingDirectory = ProjectDirectory;
    if (const TResult<void> Launched = MProcess::Launch(Program); Launched.IsError())
    {
        Finish(EBuildState::Failed, Launched.GetError().Message);
        return;
    }
    Finish(EBuildState::Launched, FString::Format("Built and started {}.", ExecutableName));
}

void MProjectBuildTask::Finish(EBuildState NewState, FStringView NewStatus)
{
    State = NewState;
    Status = FString(NewStatus);
    AppendLog(FString::Format("\n{}\n", Status));
    if (State == EBuildState::Failed || State == EBuildState::Canceled)
    {
        FLog::Warning(LogProjectBuild, "{}", Status);
    }
    else
    {
        FLog::Info(LogProjectBuild, "{}", Status);
    }
}

void MProjectBuildTask::AppendLog(FStringView Text)
{
    if (Text.IsEmpty())
    {
        return;
    }
    Log.Append(Text);
    TrimLog(Log, TakenLength, MaxLogLength);
}
