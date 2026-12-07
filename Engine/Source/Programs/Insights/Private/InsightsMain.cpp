#include "Application/Data/FApplicationDesc.h"
#include "Application/Library/FApplicationCommandLine.h"
#include "Application/MApplication.h"
#include "Application/MApplicationClient.h"
#include "CoreMinimal.h"
#include "Misc/MCommandLine.h"

static constexpr FLogCategory LogInsightsMain{"Insights"};

/**
 * The Insights viewer: the engine's profiler over the whole window, for saved traces (.mtrace
 * files) and for the live traces of running games and editors
 *
 * Command-line options:
 *   -Trace=File            the trace to show: a path, or a name in the traces folder
 *   -ExitAfterFrames=N     quit after N frames, for smoke tests
 *   -Screenshot=File       with -ExitAfterFrames, save the last frame as a PNG image
 */
int main(int ArgumentCount, char** Arguments)
{
#if ENGINE_BUILD_SHIPPING
    (void)ArgumentCount;
    (void)Arguments;
    FLog::Error(LogInsightsMain, "The Insights viewer needs a Debug or Development build: Shipping builds have no profiler.");
    return 1;
#else
    const MCommandLine CommandLine = MCommandLine::Parse(ArgumentCount, Arguments);
    FApplicationDesc Desc;
    Desc.Title = "Insights";
    Desc.UserFileName = "Insights";
    Desc.DeveloperTools = EDeveloperTools::Docked;
    Desc.DefaultLayout = "Insights";
    Desc.bDrawWorld = false;
    Desc.DeveloperKey.Reset();
    Desc.WindowWidth = 1400;
    Desc.WindowHeight = 860;
    if (const TResult<void> Applied = FApplicationCommandLine::Apply(Desc, CommandLine); Applied.IsError())
    {
        FLog::Error(LogInsightsMain, "{}", Applied.GetError().Message);
        return 1;
    }
    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc);
    if (Application.IsError())
    {
        FLog::Error(LogInsightsMain, "{}", Application.GetError().Message);
        return 1;
    }

    // The developer tools show the trace that -Trace names; the viewer has no game of its own
    MApplicationClient Viewer;
    return Application.GetValue()->Run(Viewer);
#endif
}
