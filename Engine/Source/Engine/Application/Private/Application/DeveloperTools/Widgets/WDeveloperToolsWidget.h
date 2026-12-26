#pragma once

#include "Application/CommandBar/Widgets/WCommandBarWidget.h"
#include "Application/DeveloperTools/Types/FDeveloperToolsData.h"
#include "Core/CoreMinimal.h"

#if !ENGINE_BUILD_SHIPPING

// Draws the developer overlay of Debug and Development builds: a menu bar and panels
class WDeveloperToolsWidget final
{
public: // Functions
    /** The overlay of InApplication, shown and hidden by InToggleKey, with the command bar on InBarKey */
    WDeveloperToolsWidget(class MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InBarKey);

    /** Starts the developer tools the description asks for; null when it turns them off */
    [[nodiscard]] static TUniquePtr<WDeveloperToolsWidget> Create(class MApplication& Application, const struct FApplicationDesc& Desc);

    WDeveloperToolsWidget(const WDeveloperToolsWidget&) = delete;
    WDeveloperToolsWidget& operator=(const WDeveloperToolsWidget&) = delete;

    /** Shows or hides the overlay on its key, and draws the menu bar and the command bar */
    void Update();

    /** The command bar */
    [[nodiscard]] WCommandBarWidget& GetCommandBar() { return CommandBar; }

private:
    /** Draws the menu bar: Window, View, and how to hide the overlay */
    void DrawMenuBar();

private: // Variables
    /** The application */
    class MApplication& Application;

    /** The overlay's state, which only the LDeveloperToolsLibrary library writes */
    FDeveloperToolsData Data;

    /** The command bar */
    WCommandBarWidget CommandBar;
};

#endif
