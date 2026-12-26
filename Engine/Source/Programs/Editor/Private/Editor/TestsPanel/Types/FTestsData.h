#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/TestsPanel/Types/TestsPanelTypes.h"

// The Tests panel's state: the tests, the run that goes on and what is chosen
struct FTestsData final
{
    /** The tests, in the build tool's order */
    TArray<FTestEntry> Tests;

    /** True for the engine's own tests, false for the game's */
    bool bEngine = false;

    /** True once the tests were asked for */
    bool bListed = false;

    /** Only tests with this in their name are shown */
    FString Search;

    /** The name of the test whose details are shown */
    FString Selected;

    /** The build tool at work: it lists or runs tests; null before the first time */
    TUniquePtr<class MProjectBuildTask> Task;

    /** The number of the run's background task, or 0 */
    int32 TaskId = 0;

    /** The index of the failed test whose output the next lines are, or IndexNone */
    int32 Reading = IndexNone;

    /** Why no test could run, such as errors of the compiler */
    TArray<FString> Errors;

    /** The pictures loaded for the details, by file; null when one cannot be read */
    TMap<FString, TUniquePtr<class ATextureAsset>> Pictures;
};
