#pragma once

#include "Core/CoreMinimal.h"

// Reads the options that every application understands from its command line
class LApplicationCommandLineLibrary final
{
public: // Functions
    LApplicationCommandLineLibrary() = delete;

    /** Keeps CommandLine in Desc and applies the options every application understands */
    [[nodiscard]] static TResult<void> Apply(struct FApplicationDesc& Desc, const class FCommandLine& CommandLine);

    /** Sets Desc's startup scene from -Scene; an unknown name warns and keeps the project's */
    static void ResolveStartupScene(struct FApplicationDesc& Desc, const class MAssetRegistry& Assets);

    /** Applies CommandLine to Desc, then opens the application */
    [[nodiscard]] static TUniquePtr<class MApplication> CreateApplication(struct FApplicationDesc& Desc, const class FCommandLine& CommandLine);

private:
    /** Reads -ExitAfterFrames and -Screenshot */
    [[nodiscard]] static TResult<void> ApplyExitAfterFrames(struct FApplicationDesc& Desc, const class FCommandLine& CommandLine);

    /** Reads -Size */
    [[nodiscard]] static TResult<void> ApplySize(struct FApplicationDesc& Desc, const class FCommandLine& CommandLine);

    /** Reads -Golden and -GoldenOutput */
    [[nodiscard]] static TResult<void> ApplyGolden(struct FApplicationDesc& Desc, const class FCommandLine& CommandLine);

    /** Reads -Benchmark and -BenchmarkReport */
    [[nodiscard]] static TResult<void> ApplyBenchmark(struct FApplicationDesc& Desc, const class FCommandLine& CommandLine);
};
