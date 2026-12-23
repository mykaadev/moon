#pragma once

#include "CoreMinimal.h"
#include "Developer/Stats/Data/FStatsCorner.h"
#include "Developer/Stats/UI/SStatsPanel.h"
#include "World/MSubsystem.h"

// The Stats panel, the stats corner and its console commands, added when developer tool panels are on
class MStatsTool final : public MSubsystem
{
public: // Functions
    /** A tool that has not started */
    MStatsTool();

    MStatsTool(const MStatsTool&) = delete;
    MStatsTool& operator=(const MStatsTool&) = delete;

    /** Finds the program's objects, and adds the panel and the stat commands */
    void Initialize(class MSession& Session) override;

    /** Removes the panel and the commands */
    void Deinitialize() override;

    /** Draws the stats corner while it shows something */
    void OnFrame(float DeltaTime) override;

    /** The program's frame clock; only while the panel is added */
    [[nodiscard]] const class MFrameClock& GetClock() const { return *Clock; }

    /** The program's settings; only while the panel is added */
    [[nodiscard]] const class MSettings& GetSettings() const { return *Settings; }

    /** The renderer; only while the panel is added */
    [[nodiscard]] const class MRenderer& GetRenderer() const { return *Renderer; }

private:
    /** Adds the console commands stat fps, stat unit and stat none */
    void RegisterCommands();

private: // Variables
    /** The panels the panel was added to; null while it is not added */
    class MUIPanelRegistry* Panels = nullptr;

    /** The program's frame clock; null while the panel is not added */
    const class MFrameClock* Clock = nullptr;

    /** The program's settings; null while the panel is not added */
    const class MSettings* Settings = nullptr;

    /** The renderer; null while the panel is not added */
    const class MRenderer* Renderer = nullptr;

    /** The console that has the commands; null while the panel is not added */
    class MConsole* Console = nullptr;

    /** What the stats corner shows */
    FStatsCorner Corner;

    /** Draws the panel */
    SStatsPanel Panel;
};
