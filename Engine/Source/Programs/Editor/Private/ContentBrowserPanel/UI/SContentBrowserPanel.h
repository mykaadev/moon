#pragma once

#include "Common/Library/FMenus.h"
#include "ContentBrowserPanel/Data/FContentBrowserData.h"
#include "CoreMinimal.h"

// The Content Browser panel (Assets.ContentBrowser). Along the top: the folder as a breadcrumb,
// the search, the view options, Import… and a chip for each kind of asset. Then three columns,
// which bars between them resize: the folders of Content as a striped tree; the assets of the
// folder as tiles; and the selected asset's details, actions and references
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

    /** Draws the breadcrumb, the search, the view options, Import… and the kind chips */
    void DrawToolBar();

    /** Draws the breadcrumb */
    void DrawCrumbs();

    /** Draws the search, the view options and Import… */
    void DrawSearchAndImport();

    /** Draws the row of kind chips */
    void DrawFilterChips();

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

    /** Draws the selected asset's kind, its name or the field that renames it, and the lines about it */
    void DrawDetailsHeader(const FContentDetailsView& Details);

    /** Draws where the asset is, its id, the file that keeps the id, and the last command's note */
    void DrawIdentity(const FContentDetailsView& Details);

    /** Draws Rename, Duplicate, Move… and Delete, or the rename's buttons while it is typed */
    void DrawAssetButtons(const FContentDetailsView& Details);

    /** Draws what points at the asset and what it points at */
    void DrawReferences(const FContentDetailsView& Details);

    /** Draws the Move… menu */
    void DrawMoveMenu();

    /** Draws the question before a delete, with the references that will break */
    void DrawDeleteConfirm(const FContentDetailsView& Details);

    /** Shows what an action gave, when it has something to say */
    static void Notify(const FMenus::FRunResult& Result);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The browser's state */
    FContentBrowserData Data;

    /** True when a tile was right-clicked, until its menu opens */
    bool bOpenAssetMenu = false;
};
