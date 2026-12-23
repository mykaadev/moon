#pragma once

#include "CoreMinimal.h"
#include "Developer/ConsoleVariables/Data/FConsoleVariablesData.h"
#include "Settings/MSettings.h"

// The Console Variables panel's work
class FConsoleVariables final
{
public: // Functions
    FConsoleVariables() = delete;

    /** The settings the panel shows, through its filters */
    [[nodiscard]] static TArray<FSettingInfo> GetShownSettings(const FConsoleVariablesData& Data, const MSettings& Settings);

    /** True when this run changed settings and the user has a settings file to keep them in */
    [[nodiscard]] static bool CanKeepChanges(const MSettings& Settings);

    /** True when the user has a settings file */
    [[nodiscard]] static bool HasUserFile(const MSettings& Settings);

    /** Moves this run's changes into the user's settings and saves them */
    static TResult<void> KeepChanges(MSettings& Settings);
};
