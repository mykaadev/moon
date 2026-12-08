#pragma once

#include "Benchmark/BenchmarkTypes.h"
#include "CoreMinimal.h"

// One scene's benchmark: its report, or why it failed
struct FSceneBenchmark final
{
    /** The scene's path, written Feature/Name */
    FString Scene{};

    /** Why the scene's run failed; empty when it passed */
    FString Failure{};

    /** What the run measured; empty when it failed before writing it */
    FBenchmarkReport Report{};
};
