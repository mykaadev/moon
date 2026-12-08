#pragma once

#include "Benchmarks/BenchmarksTypes.h"
#include "CoreMinimal.h"

// The scene benchmarks' report: reads each scene's own report, and writes all of them as one
// table in Markdown and as JSON, each scene's frame time beside its change from an earlier run
//
//     const TArray<FSceneBenchmark> Earlier = FSceneBenchmarkReport::ReadFolder(EarlierFolder);
//     FFileSystem::WriteTextFile(MarkdownPath, FSceneBenchmarkReport::WriteMarkdown(Results, Earlier, Heading));
class FSceneBenchmarkReport final
{
public: // Functions
    FSceneBenchmarkReport() = delete;

    /** The benchmark report of one scene's run at Path, the scene named by its Scene note */
    [[nodiscard]] static TResult<FSceneBenchmark> Read(FStringView Path);

    /** Every scene report in Folder, or in the folder of the file Folder names; empty when there is none */
    [[nodiscard]] static TArray<FSceneBenchmark> ReadFolder(FStringView Folder);

    /** The file name of the report of Scene, written Feature/Name: Feature.Name.toml */
    [[nodiscard]] static FString GetFileName(FStringView Scene);

    /** How much slower the average frame of Result is than in the run of Earlier that has its scene, in percent; empty when none has it */
    [[nodiscard]] static TOptional<double> GetChange(const FSceneBenchmark& Result, TArrayView<const FSceneBenchmark> Earlier);

    /** Results as a Markdown table under Heading, with the change from Earlier */
    [[nodiscard]] static FString WriteMarkdown(
        TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier, FStringView Heading);

    /** Results as JSON, with Heading and the change from Earlier */
    [[nodiscard]] static FString WriteJson(
        TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier, FStringView Heading);

    /** One log line per scene that Earlier also ran: its frame before and now, and the change */
    [[nodiscard]] static TArray<FString> WriteChanges(TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier);
};
