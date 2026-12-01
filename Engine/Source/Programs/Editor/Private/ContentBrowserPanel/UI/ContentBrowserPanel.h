#pragma once

#include "Common/Library/Menus.h"
#include "ContentBrowserPanel/Data/ContentBrowserData.h"
#include "CoreMinimal.h"

// The Content Browser panel (Assets.ContentBrowser), as the Assets board draws it. Along the
// top: the folder as a breadcrumb, a chip for each kind of asset, the search, the view options
// and Import…. Then three columns, which bars between them resize: the folders of Content as a
// striped tree with how many assets each holds; the assets of the folder as tiles, a picture
// for each texture; and the selected asset's details: its kind, path and id, the .meta file
// that keeps the id, Rename, Duplicate, Move… and Delete, what points at it and what it points
// at. It only draws; the FContentBrowser library does the rest over FContentBrowserData
//
// Owner of:   the browser's state (through the library only), and whether a tile's menu opens next
// Writes:     Start, Stop, BrowseTo
// Reads:      nothing
// Events:     none
// Uses:       the editor, the FContentBrowser library, the UI layer
// Saved:      nothing itself; the library keeps the columns and view options as user settings
class SContentBrowserPanel final
{
public: // Functions
    /** The content browser of InEditor */
    explicit SContentBrowserPanel(class MEditor& InEditor);

    /** Releases the pictures */
    ~SContentBrowserPanel();

    SContentBrowserPanel(const SContentBrowserPanel&) = delete;
    SContentBrowserPanel& operator=(const SContentBrowserPanel&) = delete;

    /** Registers the panel */
    void Start();

    /** Removes the panel and lets the pictures go */
    void Stop();

    /** Shows the folder of the asset Id and selects it */
    void BrowseTo(FAssetId Id);

private:
    /** Draws the panel */
    void Draw();

    /** Draws the breadcrumb, the kind chips, the search, the view options and Import… */
    void DrawToolBar();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

    /** Draws the folders, Width pixels wide */
    void DrawFolders(float Width, float Height);

    /** Draws the tiles of the assets that pass the folder and the filters */
    void DrawTiles(float Width, float Height);

    /** Draws one tile, Width pixels wide; true when it was double-clicked */
    [[nodiscard]] bool DrawTile(const FContentTileView& Tile, float Width);

    /** Draws the details of the selected asset, Width pixels wide */
    void DrawDetails(float Width, float Height);

    /** Draws the Move… menu */
    void DrawMoveMenu();

    /** Draws the question before a delete, with the references that will break */
    void DrawDeleteConfirm(const FContentDetailsView& Details);

    /** Shows what an action gave, when it has something to say */
    static void Notify(const FMenus::FRunResult& Result);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The browser's state, which only the FContentBrowser library reads and writes */
    FContentBrowserData Data;

    /** True when a tile was right-clicked, until its menu opens */
    bool bOpenAssetMenu = false;
};
