#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// The names of the editor's menus, the extension points where modules add their commands to a menu.
// Saved in no file, but modules name them, so they never change
struct FEditorMenus final
{
    /** The File menu of the main menu bar */
    static constexpr FName MainFile = FName("MainMenu.File");

    /** The Edit menu of the main menu bar */
    static constexpr FName MainEdit = FName("MainMenu.Edit");

    /** The Entity menu of the main menu bar */
    static constexpr FName MainEntity = FName("MainMenu.Entity");

    /** The Window menu of the main menu bar */
    static constexpr FName MainWindow = FName("MainMenu.Window");

    /** The Build menu of the main menu bar */
    static constexpr FName MainBuild = FName("MainMenu.Build");

    /** The Help menu of the main menu bar */
    static constexpr FName MainHelp = FName("MainMenu.Help");

    /** The menu of an entity right-clicked in the Outliner */
    static constexpr FName OutlinerContext = FName("Outliner.Context");

    /** The menu of a right-click in the viewport */
    static constexpr FName ViewportContext = FName("Viewport.Context");

    /** The menu of an asset right-clicked in the Content Browser */
    static constexpr FName ContentBrowserContext = FName("ContentBrowser.Context");

    /** The type of drag that carries an asset's id, from the Content Browser to the view and to asset fields */
    static constexpr FName AssetDrag = FName("Asset");
};
