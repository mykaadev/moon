#include "ProjectBuild/Objects/MProjectBuildTask.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Platform/Objects/MProcess.h"
#include "Projects/Libraries/LProjectsLibrary.h"

static constexpr FLogCategory LogProjectBuild = FLogCategory("Build");

TArray<FString> MProjectBuildTask::GetBuildArguments(FStringView EngineDirectory, FStringView ProjectDirectory, FStringView Configuration, FStringView GameTarget)
{
    TArray<FString> Arguments = {LPathLibrary::Combine(EngineDirectory, "Build.bat"), FString(Configuration), "--project", FString(ProjectDirectory)};
    if (!GameTarget.IsEmpty())
    {
        Arguments.Append({"--target", FString(GameTarget)});
    }
    return Arguments;
}

FString MProjectBuildTask::GetShareFolder(FStringView ProjectDirectory)
{
    // Shared.cs of the build tool puts it there
    return LPathLibrary::Combine(ProjectDirectory, "Binaries/Share");
}

TResult<TUniquePtr<MProjectBuildTask>> MProjectBuildTask::Create(FStringView EngineDirectory, FStringView ProjectFile, FStringView Configuration, EBuildTarget Target, bool bOnlyTheGame)
{
    const TResult<FProjectDescriptor> Descriptor = LProjectsLibrary::LoadDescriptor(ProjectFile);
    ENGINE_RETURN_IF_ERROR(Descriptor);

    TUniquePtr<MProjectBuildTask> Task(new MProjectBuildTask());
    Task->ProjectName = Descriptor->Name;
    Task->ProjectDirectory = LPathLibrary::GetDirectory(LPathLibrary::MakeAbsolute(ProjectFile));
    Task->EngineDirectory = FString(EngineDirectory);
    Task->Configuration = FString(Configuration);
    Task->Target = Target;

    // A game for players is a folder of its own, so it is made for a project without C++ too
    if (!LProjectsLibrary::HasCode(Task->ProjectDirectory) && Configuration != "Shipping")
    {
        Task->ReadyProjectFile = LPathLibrary::MakeAbsolute(ProjectFile);
        const bool bEditor = Target == EBuildTarget::Editor;
        if (LFileSystemLibrary::IsFile(Task->GetProgram(bEditor ? FStringView("Editor") : FStringView())[0]))
        {
            Task->Status = FString::Format("Opening {}...", Task->ProjectName);
            Task->AppendLog(FString::Format("{} has no C++ of its own, so there is nothing to build.\n", Task->ProjectName));
            return Task;
        }
    }

    const FString GameTarget = bOnlyTheGame ? LProjectsLibrary::GetGameTargetName(Task->ProjectName) : FString();
    TArray<FString> Arguments = GetBuildArguments(EngineDirectory, Task->ProjectDirectory, Task->Configuration, GameTarget);
    if (Target == EBuildTarget::Share)
    {
        Arguments.Add("--share");
    }
    ENGINE_RETURN_IF_ERROR(Task->StartBuild(MoveTemp(Arguments), FString::Format("Building {} ({})...", Task->ProjectName, Task->Configuration)));
    return Task;
}

TResult<TUniquePtr<MProjectBuildTask>> MProjectBuildTask::CreateTool(FStringView EngineDirectory, TArrayView<const FString> Arguments, FStringView Name)
{
    TUniquePtr<MProjectBuildTask> Task(new MProjectBuildTask());
    Task->ProjectName = FString(Name);
    Task->EngineDirectory = FString(EngineDirectory);
    Task->Target = EBuildTarget::Tool;
    TArray<FString> Line = {LPathLibrary::Combine(EngineDirectory, "Build.bat")};
    for (const FString& Argument : Arguments)
    {
        Line.Add(Argument);
    }
    ENGINE_RETURN_IF_ERROR(Task->StartBuild(MoveTemp(Line), FString::Format("{}...", Name)));
    return Task;
}

TResult<void> MProjectBuildTask::StartBuild(TArray<FString> Arguments, FString NewStatus)
{
    FProcessDesc Build;
    Build.Arguments = MoveTemp(Arguments);
    Build.WorkingDirectory = EngineDirectory;
    TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Build);
    ENGINE_RETURN_IF_ERROR(Process);
    BuildProcess = Process.StealValue();
    Status = MoveTemp(NewStatus);
    AppendLog(FString::Format("> {}\n", FString::Join(Build.Arguments, " ")));
    LLogLibrary::Info(LogProjectBuild, "{}", Status);
    return {};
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

    if (BuildProcess)
    {
        AppendLog(BuildProcess->ReadOutput());
        const TOptional<int32> ExitCode = BuildProcess->GetExitCode();
        if (!ExitCode.IsSet())
        {
            return;
        }
        AppendLog(BuildProcess->ReadOutput());
        if (ExitCode.GetValue() != 0)
        {
            Finish(EBuildState::Failed, Target == EBuildTarget::Tool
                ? FString::Format("{}: not all went well.", ProjectName)
                : FString::Format("The build of {} failed with exit code {}. The log below says why.", ProjectName, ExitCode.GetValue()));
            return;
        }
    }

    if (Target == EBuildTarget::Tool)
    {
        Finish(EBuildState::Succeeded, FString::Format("{}: done.", ProjectName));
    }
    else if (Target == EBuildTarget::Share)
    {
        Finish(EBuildState::Succeeded, FString::Format("{} is ready to share.", ProjectName));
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
        Taken = LMathLibrary::Max(0, Taken - Dropped);
        return;
    }
    // Untaken text was cut inside a line, so reading starts after that fragment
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
    if (BuildProcess)
    {
        BuildProcess->Kill();
    }
    if (ImportProcess)
    {
        ImportProcess->Kill();
    }
    Finish(EBuildState::Canceled, FString::Format("Canceled the build of {}.", ProjectName));
}

void MProjectBuildTask::StartImport()
{
    // The game never imports: new content files become assets first
    FProcessDesc Import;
    Import.Arguments = GetProgram("CLI");
    Import.WorkingDirectory = ProjectDirectory;
    if (!LFileSystemLibrary::IsFile(Import.Arguments[0]))
    {
        AppendLog(FString::Format("There is no '{}', so new content files are not imported.\n", Import.Arguments[0]));
        LaunchTarget();
        return;
    }

    TResult<TUniquePtr<MProcess>> Process = MProcess::Create(Import);
    if (Process.IsError())
    {
        AppendLog(FString::Format("New content files are not imported: {}\n", Process.GetError().Message));
        LaunchTarget();
        return;
    }
    ImportProcess = Process.StealValue();
    Status = FString::Format("Importing new content files of {}...", ProjectName);
    AppendLog(FString::Format("> {}\n", FString::Join(Import.Arguments, " ")));
}

TArray<FString> MProjectBuildTask::GetProgram(FStringView Kind) const
{
    if (ReadyProjectFile.IsEmpty())
    {
        const FString Name = LPlatformPathsLibrary::GetExecutableFileName(FString::Format("{}{}", ProjectName, Kind));
        return {LPathLibrary::Combine(ProjectDirectory, FString::Format("Binaries/{}/{}", Configuration, Name))};
    }
    const FString Name = LPlatformPathsLibrary::GetExecutableFileName(FString::Format("Moon{}", Kind.IsEmpty() ? FStringView("Game") : Kind));
    return {LPathLibrary::Combine(EngineDirectory, FString::Format("Binaries/{}/{}", Configuration, Name)), FString::Format("-Project={}", ReadyProjectFile)};
}

void MProjectBuildTask::LaunchTarget()
{
    FProcessDesc Program;
    Program.Arguments = GetProgram(Target == EBuildTarget::Editor ? FStringView("Editor") : FStringView());
    const FString Executable = Program.Arguments[0];
    if (!LFileSystemLibrary::IsFile(Executable))
    {
        Finish(EBuildState::Failed, FString::Format("The build finished, but '{}' does not exist.", Executable));
        return;
    }

    Program.Arguments.Append(LaunchArguments);
    Program.WorkingDirectory = ProjectDirectory;
    if (const TResult<void> Launched = MProcess::Launch(Program); Launched.IsError())
    {
        Finish(EBuildState::Failed, Launched.GetError().Message);
        return;
    }
    Finish(EBuildState::Launched, FString::Format("Started {}.", LPathLibrary::GetFileName(Executable)));
}

void MProjectBuildTask::Finish(EBuildState NewState, FStringView NewStatus)
{
    State = NewState;
    Status = FString(NewStatus);
    AppendLog(FString::Format("\n{}\n", Status));
    if (State == EBuildState::Failed || State == EBuildState::Canceled)
    {
        LLogLibrary::Warning(LogProjectBuild, "{}", Status);
    }
    else
    {
        LLogLibrary::Info(LogProjectBuild, "{}", Status);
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
