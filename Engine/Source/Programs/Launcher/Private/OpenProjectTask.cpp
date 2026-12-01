#include "OpenProjectTask.h"

#include "AssetImporter.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Platform/Process.h"
#include "ProjectDescriptor.h"

static constexpr FLogCategory LogOpenProject{"Launcher"};

TResult<TUniquePtr<MOpenProjectTask>> MOpenProjectTask::Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, ETarget Target)
{
    const TResult<FProjectDescriptor> Descriptor = FProjectDescriptor::Load(ProjectFile);
    if (Descriptor.IsError())
    {
        return Descriptor.GetError();
    }

    TUniquePtr<MOpenProjectTask> Task(new MOpenProjectTask());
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
    FLog::Info(LogOpenProject, "{}", Task->Status);
    return Task;
}

MOpenProjectTask::MOpenProjectTask() = default;

MOpenProjectTask::~MOpenProjectTask() = default;

void MOpenProjectTask::Update()
{
    if (State != EState::Building)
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
        State = EState::Failed;
        Status = FString::Format("The build of {} failed with exit code {}. The log below says why.", ProjectName, ExitCode.GetValue());
        AppendLog(FString::Format("\n{}\n", Status));
        FLog::Warning(LogOpenProject, "{}", Status);
        return;
    }

    LaunchTarget();
}

void MOpenProjectTask::Cancel()
{
    if (State != EState::Building)
    {
        return;
    }
    BuildProcess->Kill();
    State = EState::Canceled;
    Status = FString::Format("Canceled the build of {}.", ProjectName);
    AppendLog(FString::Format("\n{}\n", Status));
}

void MOpenProjectTask::LaunchTarget()
{
    const FString BaseName = Target == ETarget::Editor ? FString::Format("{}Editor", ProjectName) : ProjectName;
#if defined(_WIN32)
    const FString ExecutableName = FString::Format("{}.exe", BaseName);
#else
    const FString ExecutableName = BaseName;
#endif
    const FString Executable = FPath::Combine(ProjectDirectory, FString::Format("Binaries/{}/{}", Configuration, ExecutableName));

    if (!FFileSystem::IsFile(Executable))
    {
        State = EState::Failed;
        Status = FString::Format("The build finished, but '{}' does not exist.", Executable);
        AppendLog(FString::Format("\n{}\n", Status));
        return;
    }

    FProcessDesc Program;
    Program.Arguments = {Executable};
    Program.WorkingDirectory = ProjectDirectory;
    if (const TResult<void> Launched = MProcess::Launch(Program); Launched.IsError())
    {
        State = EState::Failed;
        Status = Launched.GetError().Message;
        AppendLog(FString::Format("\n{}\n", Status));
        return;
    }

    State = EState::Launched;
    Status = FString::Format("Built and started {}.", ExecutableName);
    AppendLog(FString::Format("\n{}\n", Status));
    FLog::Info(LogOpenProject, "{}", Status);
}

void MOpenProjectTask::AppendLog(FStringView Text)
{
    if (Text.IsEmpty())
    {
        return;
    }
    Log.Append(Text);
    if (Log.Len() > MaxLogLength)
    {
        Log = Log.Right(MaxLogLength);
    }
}
