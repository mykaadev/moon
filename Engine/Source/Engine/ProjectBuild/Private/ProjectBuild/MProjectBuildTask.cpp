#include "ProjectBuild/MProjectBuildTask.h"

#include "AssetImport/Library/FAssetImporter.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/MProcess.h"
#include "Projects/Library/FProjects.h"

static constexpr FLogCategory LogProjectBuild{"Build"};

TResult<TUniquePtr<MProjectBuildTask>> MProjectBuildTask::Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, EBuildTarget Target, bool bOnlyTheGame)
{
    const TResult<FProjectDescriptor> Descriptor = FProjects::LoadDescriptor(ProjectFile);
    if (Descriptor.IsError())
    {
        return Descriptor.GetError();
    }

    TUniquePtr<MProjectBuildTask> Task(new MProjectBuildTask());
    Task->ProjectName = Descriptor->Name;
    Task->ProjectDirectory = FPath::GetDirectory(FPath::MakeAbsolute(ProjectFile));
    Task->Configuration = FString(Configuration);
    Task->Target = Target;

    // New content files get their .meta files before the game sees the content folder
    const TResult<int32> Imported = FAssetImporter::ImportNewFiles(FPath::Combine(Task->ProjectDirectory, "Content"));
    if (Imported.IsError())
    {
        return Imported.GetError();
    }

    FProcessDesc Build;
#if defined(_WIN32)
    Build.Arguments = {"cmd.exe", "/c", FPath::Combine(EngineDirectory, "Build.bat"), Task->Configuration, "--project", Task->ProjectDirectory};
#else
    Build.Arguments = {FPath::Combine(EngineDirectory, "Build.sh"), Task->Configuration, "--project", Task->ProjectDirectory};
#endif
    if (bOnlyTheGame)
    {
        Build.Arguments.Add("--target");
        Build.Arguments.Add(Task->ProjectName);
    }
    Build.WorkingDirectory = FString(EngineDirectory);

    TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Build);
    if (Process.IsError())
    {
        return Process.GetError();
    }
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
        State = EBuildState::Failed;
        Status = FString::Format("The build of {} failed with exit code {}. The log below says why.", ProjectName, ExitCode.GetValue());
        AppendLog(FString::Format("\n{}\n", Status));
        FLog::Warning(LogProjectBuild, "{}", Status);
        return;
    }

    if (Target == EBuildTarget::None)
    {
        State = EBuildState::Succeeded;
        Status = FString::Format("Built {} ({}).", ProjectName, Configuration);
        AppendLog(FString::Format("\n{}\n", Status));
        FLog::Info(LogProjectBuild, "{}", Status);
        return;
    }
    LaunchTarget();
}

FString MProjectBuildTask::TakeNewOutput()
{
    FString Output = Log.Mid(TakenLength);
    TakenLength = Log.Len();
    return Output;
}

float MProjectBuildTask::GetProgress() const
{
    if (State == EBuildState::Succeeded || State == EBuildState::Launched)
    {
        return 1.0f;
    }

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
            const TOptional<int64> Step = Line.Mid(1, Slash - 1).ToInt64();
            const TOptional<int64> Steps = Line.Mid(Slash + 1, Close - Slash - 1).ToInt64();
            if (Step.IsSet() && Steps.IsSet() && Steps.GetValue() > 0)
            {
                return static_cast<float>(Step.GetValue()) / static_cast<float>(Steps.GetValue());
            }
        }
        End = Start > 0 ? Start - 1 : 0;
    }
    return 0.0f;
}

void MProjectBuildTask::Cancel()
{
    if (State != EBuildState::Building)
    {
        return;
    }
    BuildProcess->Kill();
    State = EBuildState::Canceled;
    Status = FString::Format("Canceled the build of {}.", ProjectName);
    FLog::Warning(LogProjectBuild, "{}", Status);
    AppendLog(FString::Format("\n{}\n", Status));
}

void MProjectBuildTask::LaunchTarget()
{
    const FString BaseName = Target == EBuildTarget::Editor ? FString::Format("{}Editor", ProjectName) : ProjectName;
#if defined(_WIN32)
    const FString ExecutableName = FString::Format("{}.exe", BaseName);
#else
    const FString ExecutableName = BaseName;
#endif
    const FString Executable = FPath::Combine(ProjectDirectory, FString::Format("Binaries/{}/{}", Configuration, ExecutableName));

    if (!FFileSystem::IsFile(Executable))
    {
        State = EBuildState::Failed;
        Status = FString::Format("The build finished, but '{}' does not exist.", Executable);
        AppendLog(FString::Format("\n{}\n", Status));
        return;
    }

    FProcessDesc Program;
    Program.Arguments = {Executable};
    Program.Arguments.Append(LaunchArguments);
    Program.WorkingDirectory = ProjectDirectory;
    if (const TResult<void> Launched = MProcess::Launch(Program); Launched.IsError())
    {
        State = EBuildState::Failed;
        Status = Launched.GetError().Message;
        AppendLog(FString::Format("\n{}\n", Status));
        return;
    }

    State = EBuildState::Launched;
    Status = FString::Format("Built and started {}.", ExecutableName);
    AppendLog(FString::Format("\n{}\n", Status));
    FLog::Info(LogProjectBuild, "{}", Status);
}

void MProjectBuildTask::AppendLog(FStringView Text)
{
    if (Text.IsEmpty())
    {
        return;
    }
    Log.Append(Text);
    if (Log.Len() > MaxLogLength)
    {
        const int32 Dropped = Log.Len() - MaxLogLength;
        Log = Log.Right(MaxLogLength);
        TakenLength = FMath::Max(0, TakenLength - Dropped);
    }
}
