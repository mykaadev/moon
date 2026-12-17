#include "Benchmarks/MSceneBenchmarkRun.h"

#include "AssetImport/Library/FCook.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetRegistry.h"
#include "Benchmarks/Library/FSceneBenchmarkReport.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Misc/Library/FBuild.h"
#include "Misc/Library/FSystem.h"
#include "Platform/MProcess.h"
#include "SceneMenu/Library/FSandboxSceneList.h"

static constexpr FLogCategory LogSceneBenchmarks("SceneBenchmarks");

// The real seconds a scene's program may run beyond ten per second of game time it measures:
// its start, the wait for its assets of up to a minute, and its warm-up
static constexpr double SceneStartSeconds = 120.0;

// Bytes in a megabyte, for the cook's sizes
static constexpr double BytesPerMegabyte = 1024.0 * 1024.0;

MSceneBenchmarkRun::MSceneBenchmarkRun(FString InProgram, TArray<FSandboxScene> InScenes, float InSeconds, FString InFolder,
    FString InEarlierFolder, const MAssetRegistry& InAssets, MJobSystem& InJobs)
    : Program(MoveTemp(InProgram)), Seconds(InSeconds), Folder(MoveTemp(InFolder)), EarlierFolder(MoveTemp(InEarlierFolder)), Assets(InAssets), Jobs(InJobs)
{
    // The loading scene runs again after the others, reading the sources
    for (const FSandboxScene& Scene : InScenes)
    {
        Runs.Add(FSceneRun(Scene, false));
    }
    for (const FSandboxScene& Scene : InScenes)
    {
        if (FSandboxSceneList::GetPath(Scene).View().Equals(LoadingScene, ECaseSensitivity::Insensitive))
        {
            Runs.Add(FSceneRun(Scene, true));
            bCookPending = true;
        }
    }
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
    if (bCookPending)
    {
        bCookPending = false;
        Cook();
    }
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
    if (Next >= Runs.Num())
    {
        return true;
    }
    StartNext();
    return false;
}

void MSceneBenchmarkRun::StartNext()
{
    const FSceneRun& Run = Runs[Next];
    ++Next;
    const FString Path = GetReportName(Run.Scene, Run.bFromSources);
    const FString Report = FPath::Combine(Folder, FSceneBenchmarkReport::GetFileName(Path));
    FLog::Info(LogSceneBenchmarks, "{} of {}: {}", Next, Runs.Num(), Path);

    // Each scene starts in a program of its own, so no scene's caches or memory weigh on the next
    FProcessDesc Desc;
    Desc.Arguments = {
        Program,
        FString::Format("-Scene={}", Run.Scene.Id.ToString()),
        FString::Format("-Benchmark={}", Seconds),
        FString::Format("-BenchmarkReport={}", Report),
        "-Offscreen",
    };
    if (Run.bFromSources)
    {
        Desc.Arguments.Add("-assets.ReadCooked=false");
    }
    TResult<TUniquePtr<MProcess>> Started = MProcess::Create(Desc);
    if (Started.IsError())
    {
        FLog::Error(LogSceneBenchmarks, "{} cannot start: {}", Path, Started.GetError().Message);
        AddFailure(Path, "cannot start");
        return;
    }
    Running = Started.StealValue();
    RunningOutput.Clear();
    RunningStart = FSystem::GetMonotonicNanoseconds();
}

void MSceneBenchmarkRun::EndRunning(int32 ExitCode)
{
    const FString Path = GetReportName(Runs[Next - 1].Scene, Runs[Next - 1].bFromSources);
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
    const FString Path = GetReportName(Runs[Next - 1].Scene, Runs[Next - 1].bFromSources);
    FLog::Error(LogSceneBenchmarks, "{} failed: {}\n{}", Path, Reason, RunningOutput);
    AddFailure(Path, Reason);
}

void MSceneBenchmarkRun::AddFailure(FStringView Path, FStringView Reason)
{
    FSceneBenchmark Failed;
    Failed.Scene = FString(Path);
    Failed.Failure = FString(Reason);
    Results.Add(MoveTemp(Failed));
}

bool MSceneBenchmarkRun::Finish() const
{
    const TArray<FSceneBenchmark> Earlier =
        EarlierFolder.IsEmpty() ? TArray<FSceneBenchmark>() : FSceneBenchmarkReport::ReadFolder(EarlierFolder);
    FString Heading = FString::Format("{} build, {} seconds of game time per scene. {}", FBuild::GetConfigurationName(), Seconds, CookSummary);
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
    return Failed == 0 && !bCookFailed && !bEarlierMissing;
}

void MSceneBenchmarkRun::Cook()
{
    TArray<FString> Models;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type == FAssetsAssetTypes::Mesh && FCookedFile::CanCook(Entry.SourcePath))
        {
            Models.Add(Entry.SourcePath);
        }
    }

    // From nothing, into a folder of the run's own, so no model is up to date already
    const FString ColdFolder = FPath::Combine(Folder, "Cooked");
    const uint64 Start = FSystem::GetMonotonicNanoseconds();
    int64 SourceBytes = 0;
    int64 CookedBytes = 0;
    for (const FString& Model : Models)
    {
        const TResult<FCook::FReport> Report = FCook::CookModel(Model, ColdFolder, Jobs);
        if (Report.IsError())
        {
            FLog::Error(LogSceneBenchmarks, "'{}' cannot be cooked: {}", Model, Report.GetError().Message);
            bCookFailed = true;
            continue;
        }
        SourceBytes += Report->SourceBytes;
        CookedBytes += Report->CookedBytes;
    }
    const double CookSeconds = FSystem::GetSecondsSince(Start);
    if (const TResult<void> Deleted = FFileSystem::DeleteDirectoryRecursively(ColdFolder); Deleted.IsError())
    {
        FLog::Warning(LogSceneBenchmarks, "The cooked files of the timed cook stay in '{}': {}", ColdFolder, Deleted.GetError().Message);
    }

    // The scenes read the project's cooked files, as games do; models cooked as they are now are skipped
    const FString ProjectCooked = FCookedFile::GetDirectory(Assets.GetContentDirectory());
    for (const FString& Model : Models)
    {
        if (const TResult<FCook::FReport> Report = FCook::CookModel(Model, ProjectCooked, Jobs); Report.IsError())
        {
            FLog::Error(LogSceneBenchmarks, "'{}' cannot be cooked: {}", Model, Report.GetError().Message);
            bCookFailed = true;
        }
    }
    CookSummary = FString::Format("Cooking all {} models from nothing took {:.2f} s on {} workers, {:.2f} MB to {:.2f} MB{}.",
        Models.Num(), CookSeconds, Jobs.GetWorkerCount(), static_cast<double>(SourceBytes) / BytesPerMegabyte,
        static_cast<double>(CookedBytes) / BytesPerMegabyte, bCookFailed ? ", some failed" : "");
    FLog::Info(LogSceneBenchmarks, "{}", CookSummary);
}

FString MSceneBenchmarkRun::GetReportName(const FSandboxScene& Scene, bool bFromSources)
{
    const FString Path = FSandboxSceneList::GetPath(Scene);
    return bFromSources ? Path + " (sources)" : Path;
}
