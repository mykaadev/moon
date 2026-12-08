#include "ProjectBuild/MProjectBuildTask.h"

#include "AssetImport/Library/FAssetImporter.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Platform/MProcess.h"
#include "Projects/Library/FProjects.h"

static constexpr FLogCategory LogProjectBuild{"Build"};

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

TResult<TUniquePtr<MProjectBuildTask>> MProjectBuildTask::Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, EBuildTarget Target, bool bOnlyTheGame)
{
    const TResult<FProjectDescriptor> Descriptor = FProjects::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Descriptor);

    TUniquePtr<MProjectBuildTask> Task(new MProjectBuildTask());
    Task->ProjectName = Descriptor->Name;
    Task->ProjectDirectory = FPath::GetDirectory(FPath::MakeAbsolute(ProjectFile));
    Task->Configuration = FString(Configuration);
    Task->Target = Target;

    // New content files get their .meta files before the game sees the content folder
    const TResult<int32> Imported = FAssetImporter::ImportNewFiles(FPath::Combine(Task->ProjectDirectory, "Content"));
    ENGINE_RETURN_IF_ERROR(Imported);

    FProcessDesc Build;
    Build.Arguments = GetBuildArguments(EngineDirectory, Task->ProjectDirectory, Task->Configuration, bOnlyTheGame ? FStringView(Task->ProjectName) : FStringView());
    Build.WorkingDirectory = FString(EngineDirectory);

    TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Build);
    ENGINE_RETURN_IF_ERROR(Process);
    Task->BuildProcess = Process.StealValue();
    Task->Status = FString::Format("Building {} ({})...", Task->ProjectName, Task->Configuration);
    if (Imported.GetValue() > 0)
    {
        Task->AppendLog(FString::Format("Imported {} new content file(s).\n", Imported.GetValue()));
    }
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
    else
    {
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
    int32 Done = 0;
    int32 Total = 0;
    GetSteps(Done, Total);
    return Total > 0 ? static_cast<float>(Done) / static_cast<float>(Total) : 0.0f;
}

void MProjectBuildTask::GetSteps(int32& OutDone, int32& OutTotal) const
{
    OutDone = 0;
    OutTotal = 0;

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
                OutDone = Step.GetValue();
                OutTotal = Steps.GetValue();
                return;
            }
        }
        End = Start > 0 ? Start - 1 : 0;
    }
}

void MProjectBuildTask::Cancel()
{
    if (State != EBuildState::Building)
    {
        return;
    }
    BuildProcess->Kill();
    Finish(EBuildState::Canceled, FString::Format("Canceled the build of {}.", ProjectName));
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
