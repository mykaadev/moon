#include "Benchmarks/MSceneBenchmarkRun.h"

#include "Benchmarks/Library/FSceneBenchmarkReport.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FBuild.h"
#include "Misc/Library/FSystem.h"
#include "Platform/MProcess.h"
#include "SceneMenu/Library/FSandboxSceneList.h"

static constexpr FLogCategory LogSceneBenchmarks{"SceneBenchmarks"};

// The real seconds a scene's program may run beyond ten per second of game time it measures:
// its start, the wait for its assets of up to a minute, and its warm-up
static constexpr double SceneStartSeconds = 120.0;

MSceneBenchmarkRun::MSceneBenchmarkRun(
    FString InProgram, TArray<FSandboxScene> InScenes, float InSeconds, FString InFolder, FString InEarlierFolder)
    : Program(MoveTemp(InProgram)), Scenes(MoveTemp(InScenes)), Seconds(InSeconds), Folder(MoveTemp(InFolder)), EarlierFolder(MoveTemp(InEarlierFolder))
{
}

MSceneBenchmarkRun::~MSceneBenchmarkRun()
{
    if (Running.IsValid())
    {
        Running->Kill();
    }
}

bool MSceneBenchmarkRun::Update()
{
    if (Running.IsValid())
    {
        RunningOutput += Running->ReadOutput();
        const TOptional<int32> ExitCode = Running->GetExitCode();
        if (ExitCode.IsSet())
        {
            EndRunning(ExitCode.GetValue());
        }
        else if (FSystem::GetSecondsSince(RunningStart) > SceneStartSeconds + 10.0 * Seconds)
        {
            Running->Kill();
            FailRunning(FString::Format("stopped after {:.0f} s", FSystem::GetSecondsSince(RunningStart)));
        }
        else
        {
            return false;
        }
    }
    if (Next >= Scenes.Num())
    {
        return true;
    }
    StartNext();
    return false;
}

void MSceneBenchmarkRun::StartNext()
{
    const FSandboxScene& Scene = Scenes[Next];
    ++Next;
    const FString Path = FSandboxSceneList::GetPath(Scene);
    const FString Report = FPath::Combine(Folder, FSceneBenchmarkReport::GetFileName(Path));
    FLog::Info(LogSceneBenchmarks, "{} of {}: {}", Next, Scenes.Num(), Path);

    // Each scene starts in a program of its own, so no scene's caches or memory weigh on the next
    FProcessDesc Desc;
    Desc.Arguments = {
        Program,
        FString::Format("-Scene={}", Scene.Id.ToString()),
        FString::Format("-Benchmark={}", Seconds),
        FString::Format("-BenchmarkReport={}", Report),
        "-Offscreen",
    };
    TResult<TUniquePtr<MProcess>> Started = MProcess::Create(Desc);
    if (Started.IsError())
    {
        FLog::Error(LogSceneBenchmarks, "{} cannot start: {}", Path, Started.GetError().Message);
        Results.Add({.Scene = Path, .Failure = "cannot start"});
        return;
    }
    Running = Started.StealValue();
    RunningOutput.Clear();
    RunningStart = FSystem::GetMonotonicNanoseconds();
}

void MSceneBenchmarkRun::EndRunning(int32 ExitCode)
{
    const FString Path = FSandboxSceneList::GetPath(Scenes[Next - 1]);
    TResult<FSceneBenchmark> Result = FSceneBenchmarkReport::Read(FPath::Combine(Folder, FSceneBenchmarkReport::GetFileName(Path)));
    if (Result.IsError())
    {
        FailRunning(FString::Format("exit code {}, {}", ExitCode, Result.GetError().Message));
        return;
    }
    // A run that measured a scene still loading writes its report but fails
    if (ExitCode != 0 && Result.GetValue().Failure.IsEmpty())
    {
        Result.GetValue().Failure = FString::Format("exit code {}", ExitCode);
    }
    if (!Result.GetValue().Failure.IsEmpty())
    {
        FLog::Error(LogSceneBenchmarks, "{} failed: {}", Path, Result.GetValue().Failure);
    }
    RunningOutput += Running->ReadOutput();
    Running.Reset();
    Results.Add(Result.StealValue());
}

void MSceneBenchmarkRun::FailRunning(FStringView Reason)
{
    RunningOutput += Running->ReadOutput();
    Running.Reset();
    const FString Path = FSandboxSceneList::GetPath(Scenes[Next - 1]);
    FLog::Error(LogSceneBenchmarks, "{} failed: {}\n{}", Path, Reason, RunningOutput);
    Results.Add({.Scene = Path, .Failure = FString(Reason)});
}

bool MSceneBenchmarkRun::Finish() const
{
    const TArray<FSceneBenchmark> Earlier =
        EarlierFolder.IsEmpty() ? TArray<FSceneBenchmark>() : FSceneBenchmarkReport::ReadFolder(EarlierFolder);
    FString Heading = FString::Format("{} build, {} seconds of game time per scene.", FBuild::GetConfigurationName(), Seconds);
    if (!EarlierFolder.IsEmpty())
    {
        Heading += FString::Format(" The change is the average frame's, against '{}'.", EarlierFolder);
    }
    const FString Markdown = FPath::Combine(Folder, "Report.md");
    if (const TResult<void> Wrote = FFileSystem::WriteTextFile(Markdown, FSceneBenchmarkReport::WriteMarkdown(Results, Earlier, Heading)); Wrote.IsError())
    {
        FLog::Error(LogSceneBenchmarks, "The report cannot be written: {}", Wrote.GetError().Message);
        return false;
    }
    const bool bEarlierMissing = !EarlierFolder.IsEmpty() && Earlier.IsEmpty();
    if (bEarlierMissing)
    {
        FLog::Error(LogSceneBenchmarks, "'{}' holds no scene reports to compare with.", EarlierFolder);
    }
    for (const FString& Line : FSceneBenchmarkReport::WriteChanges(Results, Earlier))
    {
        FLog::Info(LogSceneBenchmarks, "{}", Line);
    }
    int32 Failed = 0;
    for (const FSceneBenchmark& Result : Results)
    {
        Failed += Result.Failure.IsEmpty() ? 0 : 1;
    }
    FLog::Info(LogSceneBenchmarks, "{} scenes measured, {} failed. The report is in '{}'.", Results.Num() - Failed, Failed, Markdown);
    return Failed == 0 && !bEarlierMissing;
}
