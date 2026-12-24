#pragma once

#include "CoreMinimal.h"
#include "Developer/ConsoleVariables/UI/SConsoleVariablesPanel.h"
#include "World/MSubsystem.h"

// The Console Variables panel, added when developer tool panels are on
class MConsoleVariablesTool final : public MSubsystem
{
public: // Functions
    /** Adds the panel and the commands, when the session has the panels and the settings */
    void Initialize(class MSession& Session) override;

    /** Removes the panel and the commands */
    void Deinitialize() override;

private: // Functions
    /** Registers setting.list and setting.set, which work on Settings */
    void RegisterCommands(class MSettings& Settings);

    /** setting.list */
    [[nodiscard]] static TResult<struct FCommandResult> ListSettings(const class MSettings& Settings);

    /** setting.set */
    [[nodiscard]] static TResult<struct FCommandResult> SetSetting(class MSettings& Settings, const class MCommandArguments& Arguments);

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The commands that the tool's were added to, or null */
    class MCommands* Commands = nullptr;

    /** Draws the panel */
    SConsoleVariablesPanel Panel;
};
