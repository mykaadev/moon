#pragma once

#include "CoreMinimal.h"

// What a benchmark frame's time goes to
enum class EBenchmarkPhase : uint8
{
    Frame,      // the whole frame
    FixedSteps, // the fixed steps: the game's rules, the world's tick groups and the physics
    Update,     // the update once per frame: the game, the world and the sounds
    Render,     // making the world's frame and drawing it, the game's UI and the tools
    Present,    // handing the picture to the display, which waits for the GPU
    Count,
};

// Measures a scripted run: frames after a warm-up, each one moving the game on by the same time,
// so every machine plays the same run, and then the times of each part of a frame as a report.
// The run first waits for the scene's assets with the game's clock standing still, so the
// measured frames draw the whole scene and every run starts from the same state.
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

    /** The benchmark of a run that waits for the assets, then measures Seconds of game time at StepRate fixed steps a second after two seconds of warm-up; null without Seconds */
    [[nodiscard]] static TUniquePtr<MBenchmark> Create(TOptional<float> Seconds, float StepRate);

    /** Starts Phase now and ends the part that ran before it; Frame starts a new frame, with no part running yet */
    void StartPhase(EBenchmarkPhase Phase);

    /** Adds Nanoseconds to Phase in the frame that runs now */
    void AddPhase(EBenchmarkPhase Phase, uint64 Nanoseconds);

    /** Ends the frame that runs now and the part running in it, with Entities in the world, Sounds playing and the assets still loading or not */
    void EndFrame(int32 Entities, int32 Sounds, bool bAssetsLoading);

    /** Adds a line to the report, such as how many rocks the game made; a second note of the same name replaces the first */
    void AddNote(FStringView Name, FStringView Value);

    /** True once every measured frame has ended */
    [[nodiscard]] bool IsDone() const { return Measured >= MeasuredFrames; }

    /** True while the run waits for its assets before the warm-up; the game's clock stands still meanwhile */
    [[nodiscard]] bool IsWaitingForAssets() const { return bWaitingForAssets; }

    /** True while the frame that runs now is measured, after the warm-up */
    [[nodiscard]] bool IsMeasuring() const { return Seen >= WarmUpFrames && !IsDone(); }

    /** The frames measured so far */
    [[nodiscard]] int32 GetMeasuredCount() const { return Measured; }

    /** The average milliseconds of Phase over the measured frames */
    [[nodiscard]] double GetAverage(EBenchmarkPhase Phase) const;

    /** The milliseconds of Phase that Fraction of the measured frames stay within, such as 0.99 for all but the slowest one in a hundred */
    [[nodiscard]] double GetPercentile(EBenchmarkPhase Phase, double Fraction) const;

    /** The report as TOML text, for Program built as Build */
    [[nodiscard]] FString WriteReport(FStringView Program, FStringView Build) const;

    /** One line for the log: frames per second and frame times */
    [[nodiscard]] FString GetSummary() const;

    /** Logs the summary, writes the report of Program to ReportPath, or among the user's benchmarks when it is empty, and the trace of the last frames beside it */
    void Finish(FStringView Program, FStringView ReportPath) const;

private: // Functions
    /** Ends the wait for the assets once they have loaded, or after a time limit, at the system's steady time Now */
    void UpdateAssetWait(bool bAssetsLoading, uint64 Now);

private: // Types
    /** A line of the report that the game adds */
    struct FNote
    {
        /** Its name */
        FString Name;

        /** Its value */
        FString Value;
    };

private: // Variables
    /** The frames to measure */
    int32 MeasuredFrames = 0;

    /** The frames to let pass first, while the caches fill */
    int32 WarmUpFrames = 0;

    /** True while the run waits for its assets, before the warm-up */
    bool bWaitingForAssets = false;

    /** When the wait for the assets began, on the system's steady clock; 0 before the first frame */
    uint64 AssetWaitStart = 0;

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
    TArray<FNote> Notes;
};
