#pragma once

#include "CommandBar/UI/SCommandBar.h"
#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperToolsData.h"
#include "DeveloperTools/UI/SDeveloperConsole.h"
#include "Insights/UI/SInsights.h"

#if !ENGINE_BUILD_SHIPPING

// Draws the developer overlay of Debug and Development builds: a menu bar and panels
class SDeveloperTools final
{
public: // Functions
    /** The overlay of InApplication, shown and hidden by InToggleKey, with the command bar on InBarKey */
    SDeveloperTools(class MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InBarKey);

    /** Starts the developer tools the description asks for; null when it turns them off */
    [[nodiscard]] static TUniquePtr<SDeveloperTools> Create(class MApplication& Application, const struct FApplicationDesc& Desc);

    /** Removes the panels and stops the console and Insights */
    ~SDeveloperTools();

    SDeveloperTools(const SDeveloperTools&) = delete;
    SDeveloperTools& operator=(const SDeveloperTools&) = delete;

    /** Shows or hides the overlay on its key, and draws the menu bar, the command bar and the stats */
    void Update();

    /** The command bar */
    [[nodiscard]] SCommandBar& GetCommandBar() { return CommandBar; }

private:
    /** Adds the panels and starts the console and Insights */
    void Start();

    /** Draws the menu bar: Window, View, and how to hide the overlay */
    void DrawMenuBar();

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The overlay's state, which only the FDeveloperTools library writes */
    FDeveloperToolsData Data;

    /** The command bar */
    SCommandBar CommandBar;

    /** The stats corner and the Console Variables panel */
    SDeveloperConsole Console;

    /** The Insights panel */
    SInsights Insights;
};

#endif
