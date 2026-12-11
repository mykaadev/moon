#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// The names of the editor's menus: the groups of the Window menu, and the extension points where
// modules add their commands to a menu. Saved in no file, but modules name them, so they never change
struct FEditorMenus final
{
    /** The Window menu group of the scene tools */
    static constexpr FName Scene{"Scene"};

    /** The Window menu group of the asset tools */
    static constexpr FName Assets{"Assets"};

    /** The Window menu group of the editor's own windows */
    static constexpr FName Editor{"Editor"};

    /** The Window menu group of the logs, such as the Output Log */
    static constexpr FName Log{"Log"};

    /** The File menu of the main menu bar */
    static constexpr FName MainFile{"MainMenu.File"};

    /** The Edit menu of the main menu bar */
    static constexpr FName MainEdit{"MainMenu.Edit"};

    /** The Entity menu of the main menu bar */
    static constexpr FName MainEntity{"MainMenu.Entity"};

    /** The Window menu of the main menu bar */
    static constexpr FName MainWindow{"MainMenu.Window"};

    /** The Build menu of the main menu bar */
    static constexpr FName MainBuild{"MainMenu.Build"};

    /** The Help menu of the main menu bar */
    static constexpr FName MainHelp{"MainMenu.Help"};

    /** The menu of an entity right-clicked in the Outliner */
    static constexpr FName OutlinerContext{"Outliner.Context"};

    /** The menu of a right-click in the viewport */
    static constexpr FName ViewportContext{"Viewport.Context"};

    /** The menu of an asset right-clicked in the Content Browser */
    static constexpr FName ContentBrowserContext{"ContentBrowser.Context"};
};
