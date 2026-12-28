#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ContentBrowserPanel/Types/FContentBrowserData.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// Draws the panel of MContentBrowserTool
class WContentBrowserPanelWidget final
{
public: // Functions
    /** Draws for MContentBrowserTool, which holds what this refers to */
    WContentBrowserPanelWidget(class MEditor& InEditor, FContentBrowserData& InData);

    /** Draws the panel */
    void Draw();

private:
    /** Takes the keys that act on the selected asset, while the panel has the keyboard */
    void RunKeys();

    /** Draws the breadcrumb, the search, the filter, Import… and ⋯ */
    void DrawToolBar();

    /** Draws the breadcrumb */
    void DrawCrumbs();

    /** Draws the search, the filter menu, Import… and the ⋯ menu */
    void DrawSearchAndImport();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

    /** Draws the folders, Width pixels wide */
    void DrawFolders(float Width, float Height);

    /** Draws the tiles of the shown folder or the search */
    void DrawTiles(float Width, float Height);

    /** The height of a tile, in pixels, unless its name is typed */
    [[nodiscard]] float GetTileHeight() const;

    /** Draws one tile Width pixels wide; true when double-clicked */
    [[nodiscard]] bool DrawTile(const FContentTileView& Tile, float Width, bool& bOutOpenMenu);

    /** Lets Tile be dragged from Canvas, with Picture under the mouse; true while it is */
    [[nodiscard]] bool DragTile(const class WUICanvasWidget& Canvas, const FContentTileView& Tile, const FAssetThumbnailView& Picture);

    /** Draws the field that names the selected tile, Width pixels wide */
    void DrawRenameField(float Width);

    /** Keeps what was dropped on the folder Into, an asset or a folder, for RunDrop */
    void TakeDrop(const struct FUIDrop& Asset, const FUIDrop& Folder, FStringView Into);

    /** Moves what was dropped, once the folders are drawn */
    void RunDrop();

    /** Draws the popup menu Id, of the selection or of the shown folder with bGround */
    void DrawPopupMenu(FStringView Id, bool bOpen, bool bGround);

    /** Draws the details of the selection, Width pixels wide */
    void DrawDetails(float Width, float Height);

    /** Draws the selection's type, its name, the lines about it and where it is */
    void DrawDetailsHeader(const FContentDetailsView& Details);

    /** Draws Edit Together for several assets, or why the asset cannot change, and the Move menu while it is open */
    void DrawAssetActions(const FContentDetailsView& Details);

    /** Draws what points at the selection and what it points at */
    void DrawReferences(const FContentDetailsView& Details);

    /** Draws the Move menu */
    void DrawMoveMenu();

    /** Draws the question before a delete, with the references that will break */
    void DrawDeleteConfirm(const FContentDetailsView& Details);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The browser's state */
    FContentBrowserData& Data;

    /** What was dropped on a folder: an asset's id, or a folder's path */
    FString Dropped;

    /** The folder it was dropped on; empty when nothing was */
    FString DroppedInto;

    /** True when it is a folder */
    bool bDroppedFolder = false;
};
