#include "Benchmarks/MSceneBenchmarkRun.h"

#include "Benchmarks/Library/FSceneBenchmarkReport.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FBuild.h"
#include "Platform/MProcess.h"
#include "SceneMenu/Library/FSandboxSceneList.h"

static constexpr FLogCategory LogSceneBenchmarks{"SceneBenchmarks"};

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
        if (!ExitCode.IsSet())
        {
            return false;
        }
        EndRunning(ExitCode.GetValue());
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
        Results.Add({.Scene = Path});
        return;
    }
    Running = Started.StealValue();
    RunningOutput.Clear();
}

void MSceneBenchmarkRun::EndRunning(int32 ExitCode)
{
    RunningOutput += Running->ReadOutput();
    Running.Reset();
    const FString Path = FSandboxSceneList::GetPath(Scenes[Next - 1]);
    TResult<FSceneBenchmark> Result = FSceneBenchmarkReport::Read(FPath::Combine(Folder, FSceneBenchmarkReport::GetFileName(Path)));
    if (ExitCode != 0 || Result.IsError())
    {
        FLog::Error(LogSceneBenchmarks, "{} failed with exit code {}:\n{}", Path, ExitCode, RunningOutput);
        Results.Add({.Scene = Path});
        return;
    }
    Results.Add(Result.StealValue());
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
    const FString Json = FPath::Combine(Folder, "Report.json");
    const TResult<void> WroteMarkdown = FFileSystem::WriteTextFile(Markdown, FSceneBenchmarkReport::WriteMarkdown(Results, Earlier, Heading));
    const TResult<void> WroteJson = FFileSystem::WriteTextFile(Json, FSceneBenchmarkReport::WriteJson(Results, Earlier, Heading));
    if (WroteMarkdown.IsError() || WroteJson.IsError())
    {
        FLog::Error(LogSceneBenchmarks, "The report cannot be written: {}",
            WroteMarkdown.IsError() ? WroteMarkdown.GetError().Message : WroteJson.GetError().Message);
        return false;
    }
    if (!EarlierFolder.IsEmpty() && Earlier.IsEmpty())
    {
        FLog::Warning(LogSceneBenchmarks, "'{}' holds no scene reports to compare with.", EarlierFolder);
    }
    for (const FString& Line : FSceneBenchmarkReport::WriteChanges(Results, Earlier))
    {
        FLog::Info(LogSceneBenchmarks, "{}", Line);
    }
    int32 Failed = 0;
    for (const FSceneBenchmark& Result : Results)
    {
        Failed += Result.bPassed ? 0 : 1;
    }
    FLog::Info(LogSceneBenchmarks, "{} scenes measured, {} failed. The report is in '{}'.", Results.Num() - Failed, Failed, Markdown);
    return Failed == 0;
}
