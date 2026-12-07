#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperToolsData.h"
#include "DeveloperTools/MLogHistory.h"
#include "DeveloperTools/UI/SDeveloperConsole.h"
#include "DeveloperTools/UI/SDeveloperInput.h"
#include "Insights/UI/SInsights.h"

#if !ENGINE_BUILD_SHIPPING

// Draws the developer overlay of Debug and Development builds. A key shows or hides a menu bar
// and the panels; the engine adds the Stats, Output Log, Insights, Console Variables and Input
// panels and the console, and games add their own panels. The FDeveloperTools library does the work
class SDeveloperTools final
{
public: // Functions
    /** The overlay of InApplication, shown and hidden by InToggleKey, with the console on InConsoleKey */
    SDeveloperTools(class MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InConsoleKey);

    /** The developer tools that Application's description asks for, started; in overlay mode the panels hide until the toggle key. Null when the description turns them off */
    [[nodiscard]] static TUniquePtr<SDeveloperTools> Create(class MApplication& Application, const struct FApplicationDesc& Desc);

    /** Removes the panels and stops the console, the Input panel and Insights */
    ~SDeveloperTools();

    SDeveloperTools(const SDeveloperTools&) = delete;
    SDeveloperTools& operator=(const SDeveloperTools&) = delete;

    /** Shows or hides the overlay on its key, and draws the menu bar, the console and the Input panel's live parts. Called once per frame */
    void Update();

private:
    /** Adds the panels and starts the console, the Input panel and Insights */
    void Start();

    /** Draws the menu bar: Window, View, and how to hide the overlay */
    void DrawMenuBar();

    /** Draws the Stats panel */
    void DrawStatsPanel();

    /** Draws the Output Log panel */
    void DrawLogPanel();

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

    /** The Insights panel */
    SInsights Insights;
};

#endif
