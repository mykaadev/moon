#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperToolsData.h"
#include "DeveloperTools/MLogHistory.h"
#include "DeveloperTools/UI/SDeveloperConsole.h"
#include "DeveloperTools/UI/SDeveloperInput.h"

#if !ENGINE_BUILD_SHIPPING

// Draws the developer overlay of Debug and Development builds. A key shows or hides a menu bar
// and the panels; the engine adds the Stats, Output Log, Insights, Console Variables and Input
// panels and the console, and games add their own panels. The FDeveloperTools library does the work
class SDeveloperTools final
{
public: // Functions
    /** The overlay of InApplication, shown and hidden by InToggleKey, with the console on InConsoleKey */
    SDeveloperTools(class MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InConsoleKey);

    /** Checks that Stop ran */
    ~SDeveloperTools();

    SDeveloperTools(const SDeveloperTools&) = delete;
    SDeveloperTools& operator=(const SDeveloperTools&) = delete;

    /** Adds the panels and starts the console and the Input panel */
    void Start();

    /** Removes them */
    void Stop();

    /** Shows or hides the overlay on its key, and draws the menu bar, the console and the Input panel's live parts. Called once per frame */
    void Update();

private:
    /** Draws the menu bar: Window, View, and how to hide the overlay */
    void DrawMenuBar();

    /** Draws the Stats panel */
    void DrawStatsPanel();

    /** Draws the Output Log panel */
    void DrawLogPanel();

    /** Registers the console commands that save, open and export traces */
    void RegisterTraceCommands();

    /** Draws the Insights panel: recording, the frame graph, the timeline and the timers */
    void DrawInsightsPanel();

    /** Draws the bars of the newest frames, coloured by speed; a click selects a frame */
    void DrawFrameGraph(const FInsightsView& View);

    /** Draws Frame's zones, one track per thread; a click highlights a zone */
    void DrawTimeline(const FTraceFrame& Frame);

    /** Draws Frame's timers, one row per zone name */
    void DrawTimers(const FTraceFrame& Frame);

    /** The color a frame bar is drawn in */
    [[nodiscard]] static FColor GetSpeedColor(EFrameSpeed Speed);

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The overlay's state, which only the FDeveloperTools library writes */
    FDeveloperToolsData Data;

    /** The kept log lines, for the Output Log */
    MLogHistory LogHistory;

    /** The console and the Console Variables panel */
    SDeveloperConsole Console;

    /** The Input panel */
    SDeveloperInput InputPanel;
};

#endif
