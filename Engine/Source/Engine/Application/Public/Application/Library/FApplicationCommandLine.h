#pragma once

#include "CoreMinimal.h"

// Reads the options that every application understands from its command line
//
//     FApplicationDesc Desc;
//     if (const TResult<void> Applied = FApplicationCommandLine::Apply(Desc, CommandLine); Applied.IsError()) { ... }
//     const TUniquePtr<MApplication> Application = FApplicationCommandLine::CreateApplication(Desc, CommandLine);
class FApplicationCommandLine final
{
public: // Functions
    FApplicationCommandLine() = delete;

    /**
     * Keeps CommandLine in Desc, so that the client can read its own options, and applies the
     * options that every application understands:
     *   -ExitAfterFrames=N   quit after N frames
     *   -Screenshot=File     with -ExitAfterFrames, save the last frame as a PNG image, once every asset has loaded
     *   -Scene=Scene         start in Scene (a name, path or id) instead of the project's startup scene
     *   -Size=1920x1080      open the window this large, in screen points; a benchmark draws as many pixels
     *   -Golden=File         run the golden-image test File, a .toml file, and fail unless the frame matches its picture
     *   -GoldenOutput=Folder with -Golden, where the captured picture and the difference go; the temporary folder by default
     *   -Benchmark[=Seconds] play the game's scripted run for that much game time, 30 seconds by default, measure it, and quit
     *   -BenchmarkReport=File with -Benchmark, write the report there
     *   -Offscreen           draw without showing a window, for machines without a display
     *   -Validation          check every GPU call with the Vulkan validation layer
     *   -Verbose             write every log message: the setting log.Level at Verbose
     *   -Click=Clicks        with -ExitAfterFrames, the mouse clicks to make, such as 40:1200,300,right;50:600,400
     */
    [[nodiscard]] static TResult<void> Apply(struct FApplicationDesc& Desc, const class MCommandLine& CommandLine);

    /**
     * Turns the scene that -Scene names into Desc's startup scene, once the assets are known. A name that finds no
     * scene is a warning, and the project's startup scene stays
     */
    static void ResolveStartupScene(struct FApplicationDesc& Desc, const class MAssetRegistry& Assets);

    /** Applies CommandLine to Desc, then opens the application; logs the error and returns null when either fails */
    [[nodiscard]] static TUniquePtr<class MApplication> CreateApplication(struct FApplicationDesc& Desc, const class MCommandLine& CommandLine);

private:
    /** Reads -ExitAfterFrames and -Screenshot */
    [[nodiscard]] static TResult<void> ApplyExitAfterFrames(struct FApplicationDesc& Desc, const class MCommandLine& CommandLine);

    /** Reads -Size */
    [[nodiscard]] static TResult<void> ApplySize(struct FApplicationDesc& Desc, const class MCommandLine& CommandLine);

    /** Reads -Golden and -GoldenOutput */
    [[nodiscard]] static TResult<void> ApplyGolden(struct FApplicationDesc& Desc, const class MCommandLine& CommandLine);

    /** Reads -Benchmark and -BenchmarkReport */
    [[nodiscard]] static TResult<void> ApplyBenchmark(struct FApplicationDesc& Desc, const class MCommandLine& CommandLine);
};
