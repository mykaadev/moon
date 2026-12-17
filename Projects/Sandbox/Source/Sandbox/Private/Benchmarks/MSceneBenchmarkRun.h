#pragma once

#include "Benchmarks/BenchmarksTypes.h"
#include "CoreMinimal.h"
#include "SceneMenu/SceneMenuTypes.h"

// Runs every scene's benchmark, one after the other, each in a program of its own that this one
// starts: the same game opening the scene with -Scene and measuring it with -Benchmark, without a
// window. Each scene writes its report and its trace into the run's folder; at the end the run
// writes Report.md there, each scene beside its change from an earlier run. A scene's program
// that runs far longer than its measure is stopped and the scene marked failed.
//
// When the loading scene is among its scenes, the run first times cooking every model of the
// project from nothing, then brings the project's cooked files up to date, so the scenes load as
// games do. The loading scene runs twice: once from the cooked files and once from the models'
// sources, so its asset waits compare the two
//
//     MSceneBenchmarkRun Run(Program, Scenes, 5.0f, Folder, EarlierFolder, Assets, Jobs);
//     // each frame:
//     if (Run.Update()) { Application.RequestExit(Run.Finish() ? 0 : 1); }
class MSceneBenchmarkRun final
{
public: // Functions
    /**
     * A run of Program over Scenes for Seconds of game time each, its reports in Folder, compared with the
     * reports in EarlierFolder unless it is empty; it cooks the models of InAssets on InJobs' workers
     */
    MSceneBenchmarkRun(FString InProgram, TArray<FSandboxScene> InScenes, float InSeconds, FString InFolder,
        FString InEarlierFolder, const class MAssetRegistry& InAssets, class MJobSystem& InJobs);

    /** Stops the scene's program that runs, if one does */
    ~MSceneBenchmarkRun();

    MSceneBenchmarkRun(const MSceneBenchmarkRun&) = delete;
    MSceneBenchmarkRun& operator=(const MSceneBenchmarkRun&) = delete;

    /** Cooks first when the run needs it, which takes a while; then notes the scene whose program ended and starts the next one's. True once every scene has run */
    bool Update();

    /** The name a scene's report goes by: Scene's path, with " (sources)" when it reads the models' sources instead of their cooked files */
    [[nodiscard]] static FString GetReportName(const FSandboxScene& Scene, bool bFromSources);

    /** Writes the run's report, and logs it and the changes from the earlier run; false when cooking or a scene failed, or the earlier run has no reports */
    [[nodiscard]] bool Finish() const;

private: // Types
    /** One program to run: a scene, and whether it reads the models' sources instead of their cooked files */
    struct FSceneRun final
    {
        /** A run of InScene, from its models' sources when bInFromSources is true */
        FSceneRun(const FSandboxScene& InScene, bool bInFromSources)
            : Scene(InScene)
            , bFromSources(bInFromSources)
        {
        }

        /** The scene */
        FSandboxScene Scene;

        /** True to read every model from its source file */
        bool bFromSources = false;
    };

private: // Functions
    /** Times cooking every model into a folder of the run's own, then brings the project's cooked files up to date */
    void Cook();

    /** Starts the program of the next scene, or notes it as failed when it cannot start */
    void StartNext();

    /** Notes the end of the running scene's program, which ended with ExitCode */
    void EndRunning(int32 ExitCode);

    /** Notes the running scene as failed for Reason, with what its program printed */
    void FailRunning(FStringView Reason);

    /** Adds the scene that goes by Path to the results, as failed for Reason */
    void AddFailure(FStringView Path, FStringView Reason);

private: // Variables
    /** The scene that also runs from the models' sources, written Feature/Name */
    static constexpr FStringView LoadingScene = "Assets/Loading";

    /** The game program each scene runs in */
    FString Program;

    /** The programs to run, in order */
    TArray<FSceneRun> Runs;

    /** The game time each scene is measured for, in seconds */
    float Seconds = 5.0f;

    /** The folder of the run's reports */
    FString Folder;

    /** The folder of an earlier run's reports to compare with; empty for none */
    FString EarlierFolder;

    /** The project's assets, whose models are cooked */
    const class MAssetRegistry& Assets;

    /** The workers that cook */
    class MJobSystem& Jobs;

    /** What cooking did, for the report; empty when the run does not cook */
    FString CookSummary;

    /** True until the cook runs, when the loading scene is among the scenes */
    bool bCookPending = false;

    /** True when a model could not be cooked */
    bool bCookFailed = false;

    /** The index of the next scene to start */
    int32 Next = 0;

    /** The running scene's program; null between scenes */
    TUniquePtr<class MProcess> Running;

    /** What the running scene's program printed, shown when it fails */
    FString RunningOutput;

    /** When the running scene's program started, on the system's steady clock */
    uint64 RunningStart = 0;

    /** What each scene that ran measured, in order */
    TArray<FSceneBenchmark> Results;
};
