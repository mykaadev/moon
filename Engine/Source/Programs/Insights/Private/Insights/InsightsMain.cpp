#include "Application/Libraries/LApplicationCommandLineLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Application/Objects/MApplicationClient.h"
#include "Application/Types/FApplicationDesc.h"
#include "Core/CoreMinimal.h"
#include "Core/Misc/Types/FCommandLine.h"

/** The Insights viewer: the engine's profiler for saved and live traces */
int main(int ArgumentCount, char** Arguments)
{
#if ENGINE_BUILD_SHIPPING
    static constexpr FLogCategory LogInsightsMain = FLogCategory("Insights");
    (void)ArgumentCount;
    (void)Arguments;
    LLogLibrary::Error(LogInsightsMain, "The Insights viewer needs a Debug or Development build: Shipping builds have no profiler.");
    return 1;
#else
    const FCommandLine CommandLine = FCommandLine::FromMain(ArgumentCount, Arguments);
    FApplicationDesc Desc;
    Desc.Title = "Insights";
    Desc.UserFileName = "Insights";
    Desc.DeveloperTools = EDeveloperTools::Docked;
    Desc.DefaultLayout = "Insights";
    Desc.bDrawWorld = false;
    Desc.DeveloperKey.Reset();
    Desc.WindowWidth = 1400;
    Desc.WindowHeight = 860;
    const TUniquePtr<MApplication> Application = LApplicationCommandLineLibrary::CreateApplication(Desc, CommandLine);
    if (!Application.IsValid())
    {
        return 1;
    }

    // The developer tools show the trace that -Trace names; the viewer has no game of its own
    MApplicationClient Viewer;
    return Application->Run(Viewer);
#endif
}
