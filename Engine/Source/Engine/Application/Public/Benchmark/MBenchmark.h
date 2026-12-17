#pragma once

#include "Benchmark/BenchmarkTypes.h"
#include "CoreMinimal.h"

// Measures a scripted run: frames after a warm-up, each one moving the game on by the same time,
// so every machine plays the same run, and then the times of each part of a frame as a report.
// The run first waits for the scene's assets with the game's clock standing still, so the
// measured frames draw the whole scene and work that follows game time or fixed steps starts
// from the same state; a wait that gives up is marked in the report.
// The application makes one for -Benchmark; a game reads it to play its scripted run and adds
// notes about what it played
//
//     if (MBenchmark* const Benchmark = Application.GetBenchmark())
//     {
//         Benchmark->AddNote("Rocks", FString::Format("{}", RockCount));
//     }
class MBenchmark final
{
public: // Functions
    /** A benchmark that measures MeasuredFrames frames after WarmUpFrames that it does not */
    MBenchmark(int32 InMeasuredFrames, int32 InWarmUpFrames);

    /** The benchmark of a run that measures Seconds of game time at StepRate fixed steps a second after two seconds of warm-up; null without Seconds */
    [[nodiscard]] static TUniquePtr<MBenchmark> Create(TOptional<float> Seconds, float StepRate);

    /** Starts Phase now and ends the part that ran before it; Frame starts a new frame, with no part running yet */
    void StartPhase(EBenchmarkPhase Phase);

    /** Adds Nanoseconds to Phase in the frame that runs now */
    void AddPhase(EBenchmarkPhase Phase, uint64 Nanoseconds);

    /** Ends the frame that runs now and the part running in it, with Entities in the world and Sounds playing; a frame spent bWaiting for the assets is neither warm-up nor measured */
    void EndFrame(int32 Entities, int32 Sounds, bool bWaiting);

    /** Notes how long the run waited for its assets, in Seconds from its start, and whether they loaded or the wait gave up */
    void SetAssetWait(double Seconds, bool bLoaded);

    /** Adds a line to the report, such as how many rocks the game made; a second note of the same name replaces the first */
    void AddNote(FStringView Name, FStringView Value);

    /** True once every measured frame has ended */
    [[nodiscard]] bool IsDone() const { return Measured >= MeasuredFrames; }

    /** True while the frame that runs now is measured, after the warm-up */
    [[nodiscard]] bool IsMeasuring() const { return Seen >= WarmUpFrames && !IsDone(); }

    /** The frames measured so far */
    [[nodiscard]] int32 GetMeasuredCount() const { return Measured; }

    /** The average milliseconds of Phase over the measured frames */
    [[nodiscard]] double GetAverage(EBenchmarkPhase Phase) const;

    /** The milliseconds of Phase that Fraction of the measured frames stay within, such as 0.99 for all but the slowest one in a hundred */
    [[nodiscard]] double GetPercentile(EBenchmarkPhase Phase, double Fraction) const;

    /** False when the wait for the assets gave up, so the run measured a scene still loading */
    [[nodiscard]] bool HaveAssetsLoaded() const { return bAssetsLoaded; }

    /** What the run measured, for Program built as Build */
    [[nodiscard]] FBenchmarkReport GetReport(FStringView Program, FStringView Build) const;

    /** Report as TOML text */
    [[nodiscard]] static FString WriteReport(const FBenchmarkReport& Report);

    /** The report in the TOML file at Path; fails when the file is not one, or a value is missing */
    [[nodiscard]] static TResult<FBenchmarkReport> ReadReport(FStringView Path);

    /** The median of each GPU zone (the GPU. ones, summed in a frame) and each counter (its last value in a frame) over the frames that hold it, sorted by name */
    [[nodiscard]] static TArray<FBenchmarkMedian> GetTracedMedians(TArrayView<const struct FTraceFrame> Frames);

    /** One line for the log: frames per second and frame times */
    [[nodiscard]] FString GetSummary() const;

    /** Logs the summary, writes the report of Program to ReportPath, or among the user's benchmarks when it is empty, and the trace of the last frames beside it */
    void Finish(FStringView Program, FStringView ReportPath) const;

private:
    /** The average, the percentiles and the slowest time of Phase over the measured frames */
    [[nodiscard]] FBenchmarkTimes MakeTimes(EBenchmarkPhase Phase) const;

    /** The times that the table Table of a report's Root holds; OutMissing as ReadValue sets it */
    [[nodiscard]] static FBenchmarkTimes ReadTimes(const class FTomlNode& Root, const FString& Table, FString& OutMissing);

    /** The value at Key of a report's Root; the first key that is not there goes into OutMissing */
    [[nodiscard]] static class FTomlNode ReadValue(const class FTomlNode& Root, FStringView Key, FString& OutMissing);

private: // Variables
    /** The frames to measure */
    int32 MeasuredFrames = 0;

    /** The frames to let pass first, while the caches fill */
    int32 WarmUpFrames = 0;

    /** False when the wait for the assets gave up */
    bool bAssetsLoaded = true;

    /** How long the run waited for its assets, in seconds */
    double AssetWaitSeconds = 0.0;

    /** Frames ended, the warm-up's included */
    int32 Seen = 0;

    /** Frames measured */
    int32 Measured = 0;

    /** When the frame that runs now began, on the system's steady clock; 0 when none was started */
    uint64 FrameStart = 0;

    /** The part of the frame that runs now; Count when none does */
    EBenchmarkPhase Running = EBenchmarkPhase::Count;

    /** When the running part began, on the system's steady clock */
    uint64 RunningStart = 0;

    /** The nanoseconds of each phase in the frame that runs now */
    uint64 Current[static_cast<int32>(EBenchmarkPhase::Count)] = {};

    /** The milliseconds of each phase in each measured frame */
    TArray<double> Milliseconds[static_cast<int32>(EBenchmarkPhase::Count)];

    /** The entities summed over the measured frames, for their average */
    int64 EntitySum = 0;

    /** The most entities in a measured frame */
    int32 MostEntities = 0;

    /** The most sounds playing in a measured frame */
    int32 MostSounds = 0;

    /** The game's lines, in the order added */
    TArray<FBenchmarkNote> Notes;
};
