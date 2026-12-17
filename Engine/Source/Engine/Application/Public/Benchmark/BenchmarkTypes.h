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

// The median of one GPU zone or counter over the frames a benchmark's trace keeps
struct FBenchmarkMedian final
{
    /** A median without a name yet */
    FBenchmarkMedian() = default;

    /** The median InMedian of the zone or counter InName */
    FBenchmarkMedian(FStringView InName, double InMedian)
        : Name(InName)
        , Median(InMedian)
    {
    }

    /** The zone or counter, such as GPU.Frame or Render.Triangles */
    FString Name;

    /** Its median: milliseconds for a zone, the value for a counter */
    double Median = 0.0;
};

// The milliseconds one part of a frame took over a benchmark's measured frames
struct FBenchmarkTimes final
{
    /** The average */
    double Average = 0.0;

    /** The time half the frames stay within */
    double Median = 0.0;

    /** The time 95 frames in a hundred stay within */
    double P95 = 0.0;

    /** The time 99 frames in a hundred stay within */
    double P99 = 0.0;

    /** The slowest frame's */
    double Most = 0.0;
};

// A line a game adds to its benchmark report, such as how many rocks it made
struct FBenchmarkNote final
{
    /** A line without a name yet */
    FBenchmarkNote() = default;

    /** A line named InName that says InValue */
    FBenchmarkNote(FStringView InName, FStringView InValue)
        : Name(InName)
        , Value(InValue)
    {
    }

    /** Its name */
    FString Name;

    /** Its value */
    FString Value;
};

// What a benchmark run measured: the report it writes as TOML and reads back
//
//     const TResult<FBenchmarkReport> Report = MBenchmark::ReadReport(Path);
//     const double FrameMs = Report.GetValue().Times[static_cast<int32>(EBenchmarkPhase::Frame)].Average;
struct FBenchmarkReport final
{
    /** The program that ran */
    FString Program;

    /** The build it ran as, such as Development */
    FString Build;

    /** The frames measured */
    int32 Frames = 0;

    /** The frames let pass before them, while the caches filled */
    int32 WarmUpFrames = 0;

    /** Frames per second, on average */
    double AverageFps = 0.0;

    /** Frames per second of the slowest one frame in a hundred */
    double OnePercentLowFps = 0.0;

    /** The entities in a measured frame, on average */
    int64 AverageEntities = 0;

    /** The most entities in a measured frame */
    int64 MostEntities = 0;

    /** The most sounds playing in a measured frame */
    int64 MostSounds = 0;

    /** How long the run waited for its assets before the warm-up, in seconds */
    double AssetWaitSeconds = 0.0;

    /** False when the wait gave up and the run measured a scene still loading */
    bool bAssetsLoaded = true;

    /** The game's lines */
    TArray<FBenchmarkNote> Notes;

    /** The medians of the GPU zones and the counters over the frames the trace keeps, sorted by name; none without a trace */
    TArray<FBenchmarkMedian> Traced;

    /** The milliseconds of each part of a frame, indexed by EBenchmarkPhase */
    FBenchmarkTimes Times[static_cast<int32>(EBenchmarkPhase::Count)]{};
};
