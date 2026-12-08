#pragma once

#include "Benchmarks/BenchmarksTypes.h"
#include "CoreMinimal.h"

// The scene benchmarks' report: reads each scene's own report, and writes all of them as one
// Markdown table, each scene's frame time beside its change from an earlier run
//
//     const TArray<FSceneBenchmark> Earlier = FSceneBenchmarkReport::ReadFolder(EarlierFolder);
//     FFileSystem::WriteTextFile(MarkdownPath, FSceneBenchmarkReport::WriteMarkdown(Results, Earlier, Heading));
class FSceneBenchmarkReport final
{
public: // Functions
    FSceneBenchmarkReport() = delete;

    /** The benchmark of one scene's run from its report at Path, the scene named by its Scene note; failed when the run measured a scene still loading */
    [[nodiscard]] static TResult<FSceneBenchmark> Read(FStringView Path);

    /** Every scene report in Folder; empty when there is none */
    [[nodiscard]] static TArray<FSceneBenchmark> ReadFolder(FStringView Folder);

    /** The file name of the report of Scene, written Feature/Name: Feature.Name.toml */
    [[nodiscard]] static FString GetFileName(FStringView Scene);

    /** The average frame of Result, in milliseconds */
    [[nodiscard]] static double GetFrameMs(const FSceneBenchmark& Result);

    /** The run in Earlier of Result's scene, when both passed; null when there is none */
    [[nodiscard]] static const FSceneBenchmark* FindEarlier(const FSceneBenchmark& Result, TArrayView<const FSceneBenchmark> Earlier);

    /** Results as a Markdown table under Heading, with each average frame's change from Earlier in percent */
    [[nodiscard]] static FString WriteMarkdown(
        TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier, FStringView Heading);

    /** One log line per scene that Earlier also ran: its frame before and now, and the change */
    [[nodiscard]] static TArray<FString> WriteChanges(TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier);

private: // Functions
    /** How much slower Now's average frame is than Before's, in percent */
    [[nodiscard]] static double GetChange(const FSceneBenchmark& Now, const FSceneBenchmark& Before);
};
