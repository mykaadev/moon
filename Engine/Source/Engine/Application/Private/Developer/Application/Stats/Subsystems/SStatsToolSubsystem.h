#pragma once

#include "Application/Stats/Types/FStatsCorner.h"
#include "Application/Stats/Widgets/WStatsPanelWidget.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// The Stats panel, the stats corner and its console commands, added when developer tool panels are on
class SStatsToolSubsystem final : public SSubsystem
{
public: // Functions
    /** A tool that has not started */
    SStatsToolSubsystem();

    SStatsToolSubsystem(const SStatsToolSubsystem&) = delete;
    SStatsToolSubsystem& operator=(const SStatsToolSubsystem&) = delete;

    /** Finds the program's objects, and adds the panel and the stat commands */
    void Initialize(class MSession& Session) override;

    /** Removes the panel and the commands */
    void Deinitialize() override;

    /** Draws the stats corner while it shows something */
    void OnFrame(float DeltaTime) override;

    /** The program's frame clock; only while the panel is added */
    [[nodiscard]] const class MFrameClock& GetClock() const { return *Clock; }

    /** The program's settings; only while the panel is added */
    [[nodiscard]] const class MSettingRegistry& GetSettings() const { return *Settings; }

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
    const class MSettingRegistry* Settings = nullptr;

    /** The renderer; null while the panel is not added */
    const class MRenderer* Renderer = nullptr;

    /** The console that has the commands; null while the panel is not added */
    class MConsole* Console = nullptr;

    /** What the stats corner shows */
    FStatsCorner Corner;

    /** Draws the panel */
    WStatsPanelWidget Panel;
};
