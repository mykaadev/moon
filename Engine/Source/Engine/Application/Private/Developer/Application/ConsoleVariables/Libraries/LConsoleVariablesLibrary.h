#pragma once

#include "Application/ConsoleVariables/Types/FConsoleVariablesData.h"
#include "Core/CoreMinimal.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

// The Console Variables panel's work
class LConsoleVariablesLibrary final
{
public: // Functions
    LConsoleVariablesLibrary() = delete;

    /** The settings the panel shows, through its filters */
    [[nodiscard]] static TArray<FSettingInfo> GetShownSettings(const FConsoleVariablesData& Data, const MSettingRegistry& Settings);

    /** True when this run changed settings and the user has a settings file to keep them in */
    [[nodiscard]] static bool CanKeepChanges(const MSettingRegistry& Settings);

    /** True when the user has a settings file */
    [[nodiscard]] static bool HasUserFile(const MSettingRegistry& Settings);

    /** Moves this run's changes into the user's settings and saves them */
    static TResult<void> KeepChanges(MSettingRegistry& Settings);
};
