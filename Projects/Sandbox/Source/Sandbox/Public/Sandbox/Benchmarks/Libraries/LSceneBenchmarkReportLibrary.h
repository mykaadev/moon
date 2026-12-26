#pragma once

#include "Core/CoreMinimal.h"
#include "Sandbox/Benchmarks/Types/BenchmarksTypes.h"

// The scene benchmarks' report: reads each scene's report and writes one Markdown table
class LSceneBenchmarkReportLibrary final
{
public: // Functions
    LSceneBenchmarkReportLibrary() = delete;

    /** The benchmark of one scene's run from its report at Path */
    [[nodiscard]] static TResult<FSceneBenchmark> Read(FStringView Path);

    /** Every scene report in Folder; empty when there is none */
    [[nodiscard]] static TArray<FSceneBenchmark> ReadFolder(FStringView Folder);

    /** The file name of the report of Scene, written Feature/Name: Feature.Name.toml */
    [[nodiscard]] static FString GetFileName(FStringView Scene);

    /** The average frame of Result, in milliseconds */
    [[nodiscard]] static double GetFrameMs(const FSceneBenchmark& Result);

    /** The run in Earlier of Result's scene, when both passed; null when there is none */
    [[nodiscard]] static const FSceneBenchmark* FindEarlier(const FSceneBenchmark& Result, TArrayView<const FSceneBenchmark> Earlier);

    /** Results as a Markdown table under Heading, with each frame's change from Earlier */
    [[nodiscard]] static FString WriteMarkdown(
        TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier, FStringView Heading);

    /** One log line per scene that Earlier also ran: its frame before and now, and the change */
    [[nodiscard]] static TArray<FString> WriteChanges(TArrayView<const FSceneBenchmark> Results, TArrayView<const FSceneBenchmark> Earlier);

private: // Functions
    /** How much slower Now's average frame is than Before's, in percent */
    [[nodiscard]] static double GetChange(const FSceneBenchmark& Now, const FSceneBenchmark& Before);
};
