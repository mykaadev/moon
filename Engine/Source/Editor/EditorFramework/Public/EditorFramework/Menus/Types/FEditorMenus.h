#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// The names of the editor's menus, where modules add commands; they never change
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

    /** The menu of an asset right-clicked in the Content Browser. With a type after it, such as
     * "ContentBrowser.Context.Texture", only that of the assets of the type */
    static constexpr FName ContentBrowserContext = FName("ContentBrowser.Context");

    /** What can be made of all pieces of a texture, beside its pieces in the sprite editor */
    static constexpr FName SpriteSheet = FName("SpriteEditor.Sheet");

    /** The drag type that carries an asset's id */
    static constexpr FName AssetDrag = FName("Asset");
};
