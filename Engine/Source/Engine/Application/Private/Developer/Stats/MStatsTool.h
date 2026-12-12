#pragma once

#include "CoreMinimal.h"
#include "Developer/Stats/UI/SStatsPanel.h"
#include "World/MSubsystem.h"

// The Stats panel as a tool: a session subsystem that adds the panel when the program shows
// developer tools
class MStatsTool final : public MSubsystem
{
public: // Functions
    /** A tool that has not started */
    MStatsTool() = default;

    /** Removes the panel */
    ~MStatsTool() override;

    MStatsTool(const MStatsTool&) = delete;
    MStatsTool& operator=(const MStatsTool&) = delete;

    /** Adds the panel when the program shows developer tools */
    void Initialize(class MSession& Session) override;

    /** Removes the panel */
    void Deinitialize() override;

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** Draws the panel; null while it is not added */
    TUniquePtr<SStatsPanel> Panel;
};
