#pragma once

#include "CoreMinimal.h"
#include "Developer/ConsoleVariables/UI/SConsoleVariablesPanel.h"
#include "World/MSubsystem.h"

// The Console Variables panel, added when developer tool panels are on
class MConsoleVariablesTool final : public MSubsystem
{
public: // Functions
    /** Adds the panel, when the session has the panels and the settings */
    void Initialize(class MSession& Session) override;

    /** Removes the panel */
    void Deinitialize() override;

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** Draws the panel */
    SConsoleVariablesPanel Panel;
};
