#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperToolsData.h"

#if !ENGINE_BUILD_SHIPPING

// The developer overlay's work: showing and hiding it, running the keys of commands, the Stats
// panel's rows, and the Output Log's filtering
class FDeveloperTools final
{
public: // Functions
    FDeveloperTools() = delete;

    /** Shows or hides the overlay's panels when its key was pressed this frame, and runs the command whose keys were pressed */
    static void Update(FDeveloperToolsData& Data, class MApplication& Application);

    /** True while the overlay's menu bar shows */
    [[nodiscard]] static bool IsMenuBarShown(const FDeveloperToolsData& Data, class MApplication& Application);

    /** The Stats panel's rows */
    [[nodiscard]] static TArray<FStatRow> GetStats(class MApplication& Application);

    /** The Output Log's lines through the filters */
    [[nodiscard]] static FLogView GetLog(const FDeveloperToolsData& Data, const class MLogHistory& History);

    /** Sets the Output Log's text filter, and its level filter */
    static void SetLogFilter(FDeveloperToolsData& Data, FStringView Filter);
    static void SetLogLevel(FDeveloperToolsData& Data, int32 Level);

    /** Forgets the kept log lines */
    static void ClearLog(class MLogHistory& History);
};

#endif
