#pragma once

#include "CoreMinimal.h"
#include "Developer/Stats/UI/SStatsPanel.h"
#include "World/MSubsystem.h"

// The Stats panel as a tool: a session subsystem that adds the panel when the session has the
// developer tools' panels
class MStatsTool final : public MSubsystem
{
public: // Functions
    /** A tool that has not started */
    MStatsTool();

    MStatsTool(const MStatsTool&) = delete;
    MStatsTool& operator=(const MStatsTool&) = delete;

    /** Finds the frame clock, the settings and the renderer, and adds the panel, when the session has the panels */
    void Initialize(class MSession& Session) override;

    /** Removes the panel */
    void Deinitialize() override;

    /** The program's frame clock; only while the panel is added */
    [[nodiscard]] const class MFrameClock& GetClock() const { return *Clock; }

    /** The program's settings; only while the panel is added */
    [[nodiscard]] const class MSettings& GetSettings() const { return *Settings; }

    /** The renderer; only while the panel is added */
    [[nodiscard]] const class MRenderer& GetRenderer() const { return *Renderer; }

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The program's frame clock; null while the panel is not added */
    const class MFrameClock* Clock = nullptr;

    /** The program's settings; null while the panel is not added */
    const class MSettings* Settings = nullptr;

    /** The renderer; null while the panel is not added */
    const class MRenderer* Renderer = nullptr;

    /** Draws the panel */
    SStatsPanel Panel;
};
