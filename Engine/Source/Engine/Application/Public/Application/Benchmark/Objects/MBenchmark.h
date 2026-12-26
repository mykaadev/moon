#pragma once

#include "Application/Benchmark/Types/BenchmarkTypes.h"
#include "Core/CoreMinimal.h"

// Measures a scripted run after a warm-up and reports frame part times
class MBenchmark final
{
public: // Functions
    /** A benchmark that measures MeasuredFrames frames after WarmUpFrames that it does not */
    MBenchmark(int32 InMeasuredFrames, int32 InWarmUpFrames);

    /** The benchmark of a run measuring Seconds of game time at StepRate; null without Seconds */
    [[nodiscard]] static TUniquePtr<MBenchmark> Create(TOptional<float> Seconds, float StepRate);

    /** Starts Phase now and ends the part that ran before it */
    void StartPhase(EBenchmarkPhase Phase);

    /** Adds Nanoseconds to Phase in the frame that runs now */
    void AddPhase(EBenchmarkPhase Phase, uint64 Nanoseconds);

    /** Ends the frame and its running part */
    void EndFrame(int32 Entities, int32 Sounds, bool bWaiting);

    /** Notes how long the run waited for its assets, in Seconds */
    void SetAssetWait(double Seconds, bool bLoaded);

    /** Adds a line to the report; a second note of the same name replaces the first */
    void AddNote(FStringView Name, FStringView Value);

    /** True once every measured frame has ended */
    [[nodiscard]] bool IsDone() const { return Measured >= MeasuredFrames; }

    /** True while the frame that runs now is measured, after the warm-up */
    [[nodiscard]] bool IsMeasuring() const { return Seen >= WarmUpFrames && !IsDone(); }

    /** The frames measured so far */
    [[nodiscard]] int32 GetMeasuredCount() const { return Measured; }

    /** The average milliseconds of Phase over the measured frames */
    [[nodiscard]] double GetAverage(EBenchmarkPhase Phase) const;

    /** The milliseconds of Phase that Fraction of measured frames stay within, such as 0.99 */
    [[nodiscard]] double GetPercentile(EBenchmarkPhase Phase, double Fraction) const;

    /** False when the wait for the assets gave up, so the run measured a scene still loading */
    [[nodiscard]] bool HaveAssetsLoaded() const { return bAssetsLoaded; }

    /** What the run measured, for Program built as Build */
    [[nodiscard]] FBenchmarkReport GetReport(FStringView Program, FStringView Build) const;

    /** Report as TOML text */
    [[nodiscard]] static FString WriteReport(const FBenchmarkReport& Report);

    /** The report in the TOML file at Path; fails when the file is not one, or a value is missing */
    [[nodiscard]] static TResult<FBenchmarkReport> ReadReport(FStringView Path);

    /** The median of each GPU zone and counter over the frames that hold it, sorted by name */
    [[nodiscard]] static TArray<FBenchmarkMedian> GetTracedMedians(TArrayView<const struct FTraceFrame> Frames);

    /** One line for the log: frames per second and frame times */
    [[nodiscard]] FString GetSummary() const;

    /** Logs the summary and writes the report and trace */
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
