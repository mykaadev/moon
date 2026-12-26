#include "Sandbox/Benchmarks/Objects/MSceneBenchmarkRun.h"

#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/AssetImport/Libraries/LCookLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Platform/Objects/MProcess.h"
#include "Sandbox/Benchmarks/Libraries/LSceneBenchmarkReportLibrary.h"
#include "Sandbox/SceneMenu/Libraries/LSandboxSceneListLibrary.h"

static constexpr FLogCategory LogSceneBenchmarks("SceneBenchmarks");

// The real seconds a scene's program may run beyond ten per second of game time it measures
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
        if (LSandboxSceneListLibrary::GetPath(Scene).View().Equals(LoadingScene, ECaseSensitivity::Insensitive))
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
        else if (LSystemLibrary::GetSecondsSince(RunningStart) > SceneStartSeconds + 10.0 * Seconds)
        {
            Running->Kill();
            FailRunning(FString::Format("stopped after {:.0f} s", LSystemLibrary::GetSecondsSince(RunningStart)));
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
    const FString Report = LPathLibrary::Combine(Folder, LSceneBenchmarkReportLibrary::GetFileName(Path));
    LLogLibrary::Info(LogSceneBenchmarks, "{} of {}: {}", Next, Runs.Num(), Path);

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
        LLogLibrary::Error(LogSceneBenchmarks, "{} cannot start: {}", Path, Started.GetError().Message);
        AddFailure(Path, "cannot start");
        return;
    }
    Running = Started.StealValue();
    RunningOutput.Clear();
    RunningStart = LSystemLibrary::GetMonotonicNanoseconds();
}

void MSceneBenchmarkRun::EndRunning(int32 ExitCode)
{
    const FString Path = GetReportName(Runs[Next - 1].Scene, Runs[Next - 1].bFromSources);
    TResult<FSceneBenchmark> Result = LSceneBenchmarkReportLibrary::Read(LPathLibrary::Combine(Folder, LSceneBenchmarkReportLibrary::GetFileName(Path)));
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
        LLogLibrary::Error(LogSceneBenchmarks, "{} failed: {}", Path, Result.GetValue().Failure);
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
    LLogLibrary::Error(LogSceneBenchmarks, "{} failed: {}\n{}", Path, Reason, RunningOutput);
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
        EarlierFolder.IsEmpty() ? TArray<FSceneBenchmark>() : LSceneBenchmarkReportLibrary::ReadFolder(EarlierFolder);
    FString Heading = FString::Format("{} build, {} seconds of game time per scene. {}", LBuildLibrary::GetConfigurationName(), Seconds, CookSummary);
    if (!EarlierFolder.IsEmpty())
    {
        Heading += FString::Format(" The change is the average frame's, against '{}'.", EarlierFolder);
    }
    const FString Markdown = LPathLibrary::Combine(Folder, "Report.md");
    if (const TResult<void> Wrote = LFileSystemLibrary::WriteTextFile(Markdown, LSceneBenchmarkReportLibrary::WriteMarkdown(Results, Earlier, Heading)); Wrote.IsError())
    {
        LLogLibrary::Error(LogSceneBenchmarks, "The report cannot be written: {}", Wrote.GetError().Message);
        return false;
    }
    const bool bEarlierMissing = !EarlierFolder.IsEmpty() && Earlier.IsEmpty();
    if (bEarlierMissing)
    {
        LLogLibrary::Error(LogSceneBenchmarks, "'{}' holds no scene reports to compare with.", EarlierFolder);
    }
    for (const FString& Line : LSceneBenchmarkReportLibrary::WriteChanges(Results, Earlier))
    {
        LLogLibrary::Info(LogSceneBenchmarks, "{}", Line);
    }
    int32 Failed = 0;
    for (const FSceneBenchmark& Result : Results)
    {
        Failed += Result.Failure.IsEmpty() ? 0 : 1;
    }
    LLogLibrary::Info(LogSceneBenchmarks, "{} scenes measured, {} failed. The report is in '{}'.", Results.Num() - Failed, Failed, Markdown);
    return Failed == 0 && !bCookFailed && !bEarlierMissing;
}

void MSceneBenchmarkRun::Cook()
{
    TArray<FString> Models;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Type == FAssetsAssetTypes::Mesh && LCookedFileLibrary::CanCook(Entry.File))
        {
            Models.Add(Entry.File);
        }
    }

    // From nothing, into a folder of the run's own, so no model is up to date already
    const FString ColdFolder = LPathLibrary::Combine(Folder, "Cooked");
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    int64 SourceBytes = 0;
    int64 CookedBytes = 0;
    for (const FString& Model : Models)
    {
        const TResult<LCookLibrary::FReport> Report = LCookLibrary::CookModel(Model, ColdFolder, Jobs);
        if (Report.IsError())
        {
            LLogLibrary::Error(LogSceneBenchmarks, "'{}' cannot be cooked: {}", Model, Report.GetError().Message);
            bCookFailed = true;
            continue;
        }
        SourceBytes += Report->SourceBytes;
        CookedBytes += Report->CookedBytes;
    }
    const double CookSeconds = LSystemLibrary::GetSecondsSince(Start);
    if (const TResult<void> Deleted = LFileSystemLibrary::DeleteDirectoryRecursively(ColdFolder); Deleted.IsError())
    {
        LLogLibrary::Warning(LogSceneBenchmarks, "The cooked files of the timed cook stay in '{}': {}", ColdFolder, Deleted.GetError().Message);
    }

    // The scenes read the project's cooked files, as games do
    const FString ProjectCooked = LCookedFileLibrary::GetDirectory(Assets.GetContentDirectory());
    for (const FString& Model : Models)
    {
        if (const TResult<LCookLibrary::FReport> Report = LCookLibrary::CookModel(Model, ProjectCooked, Jobs); Report.IsError())
        {
            LLogLibrary::Error(LogSceneBenchmarks, "'{}' cannot be cooked: {}", Model, Report.GetError().Message);
            bCookFailed = true;
        }
    }
    CookSummary = FString::Format("Cooking all {} models from nothing took {:.2f} s on {} workers, {:.2f} MB to {:.2f} MB{}.",
        Models.Num(), CookSeconds, Jobs.GetWorkerCount(), static_cast<double>(SourceBytes) / BytesPerMegabyte,
        static_cast<double>(CookedBytes) / BytesPerMegabyte, bCookFailed ? ", some failed" : "");
    LLogLibrary::Info(LogSceneBenchmarks, "{}", CookSummary);
}

FString MSceneBenchmarkRun::GetReportName(const FSandboxScene& Scene, bool bFromSources)
{
    const FString Path = LSandboxSceneListLibrary::GetPath(Scene);
    return bFromSources ? Path + " (sources)" : Path;
}
