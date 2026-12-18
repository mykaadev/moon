#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperConsoleData.h"
#include "Settings/MSettings.h"
#include "UI/UITypes.h"

#if !ENGINE_BUILD_SHIPPING

// The developer console's work
class FDeveloperConsole final
{
public: // Functions
    FDeveloperConsole() = delete;

    /** Adds the stat and exposure commands and greets in the console */
    static void Start(FDeveloperConsoleData& Data, class MApplication& Application);

    /** Removes the stat and exposure commands */
    static void Stop(FDeveloperConsoleData& Data, class MApplication& Application);

    /** True while the stats corner shows */
    [[nodiscard]] static bool IsStatsShown(const FDeveloperConsoleData& Data);

    /** The stats corner's lines; "Insights paused" is the last one while the trace does not record */
    [[nodiscard]] static TArray<FString> GetStatsLines(const FDeveloperConsoleData& Data, class MApplication& Application);

    /** Filters the Console Variables panel by name, and by type (0 all, 1 cheats, 2 read at start) */
    static void SetVariableFilter(FDeveloperConsoleData& Data, FStringView Filter);
    static void SetVariableType(FDeveloperConsoleData& Data, int32 Type);

    /** The settings the panel shows, through its filters */
    [[nodiscard]] static TArray<FSettingInfo> GetShownSettings(const FDeveloperConsoleData& Data, const MSettings& Settings);

    /** Changes the setting Name to Value for this run */
    static TResult<void> SetValue(class MApplication& Application, FStringView Name, FStringView Value);

    /** Undoes this run's change to the setting Name */
    static void ResetValue(class MApplication& Application, FStringView Name);

    /** True when this run changed settings and the user has a settings file to keep them in */
    [[nodiscard]] static bool CanKeepChanges(const MSettings& Settings);

    /** True when the user has a settings file */
    [[nodiscard]] static bool HasUserFile(const MSettings& Settings);

    /** Moves this run's changes into the user's settings and saves them */
    static TResult<void> KeepChanges(class MApplication& Application);
};

#endif
