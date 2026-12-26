#pragma once

#include "Application/ConsoleVariables/Widgets/WConsoleVariablesPanelWidget.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// The Console Variables panel, added when developer tool panels are on
class SConsoleVariablesToolSubsystem final : public SSubsystem
{
public: // Functions
    /** Adds the panel and the commands, when the session has the panels and the settings */
    void Initialize(class MSession& Session) override;

    /** Removes the panel and the commands */
    void Deinitialize() override;

private: // Functions
    /** Registers setting.list and setting.set, which work on Settings */
    void RegisterCommands(class MSettingRegistry& Settings);

    /** setting.list */
    [[nodiscard]] static TResult<struct FCommandResult> ListSettings(const class MSettingRegistry& Settings);

    /** setting.set */
    [[nodiscard]] static TResult<struct FCommandResult> SetSetting(class MSettingRegistry& Settings, const class FCommandArguments& Arguments);

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The commands that the tool's were added to, or null */
    class MCommandRegistry* Commands = nullptr;

    /** Draws the panel */
    WConsoleVariablesPanelWidget Panel;
};
