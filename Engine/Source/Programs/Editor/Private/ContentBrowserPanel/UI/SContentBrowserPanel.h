#pragma once

#include "ContentBrowserPanel/Data/FContentBrowserData.h"
#include "CoreMinimal.h"
#include "Menus/Library/FMenus.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Content Browser panel (Assets.ContentBrowser). Along the top: the folder as a breadcrumb,
// the search, the filter, Import… and ⋯. Then three columns,
// which bars between them resize: the folders of Content as a striped tree; the assets of the
// folder as tiles; and the selected asset's details, actions and references
class SContentBrowserPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::ContentBrowser;

    /** The content browser of InEditor */
    explicit SContentBrowserPanel(class MEditor& InEditor);

    /** Releases the pictures */
    ~SContentBrowserPanel() override;

    /** Takes the files that came in, whether the panel shows or not */
    void Update() override;

    /** Shows the folder of the asset Id and selects it */
    void BrowseTo(FAssetId Id);

    /** The selected asset, the last clicked of several; not valid when none is */
    [[nodiscard]] FAssetId GetSelected() const { return Data.Selected; }

    /** True when the asset Id is selected, alone or with others */
    [[nodiscard]] bool IsSelected(FAssetId Id) const { return Data.SelectedAssets.Contains(Id); }

private:
    /** Draws the panel */
    void Draw();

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

    /** Draws one tile, Width pixels wide; true when it was double-clicked. bOutOpenMenu turns true when its menu should open */
    [[nodiscard]] bool DrawTile(const FContentTileView& Tile, float Width, bool& bOutOpenMenu);

    /** Lets Tile be dragged from Canvas, with Picture under the mouse; true while it is */
    [[nodiscard]] bool DragTile(const class SUICanvas& Canvas, const FContentTileView& Tile, const FAssetThumbnailView& Picture);

    /** Draws the field that names the selected tile, Width pixels wide */
    void DrawRenameField(float Width);

    /** Gives the selected tile the name being typed, before a click selects or shows something else */
    void LeaveRename();

    /** Keeps what was dropped on the folder Into, an asset or a folder, for RunDrop */
    void TakeDrop(const struct FUIDrop& Asset, const FUIDrop& Folder, FStringView Into);

    /** Moves what was dropped, once the folders are drawn */
    void RunDrop();

    /** Draws the popup menu Id, of the selection or with bGround of the shown folder; opens it first with bOpen */
    void DrawPopupMenu(FStringView Id, bool bOpen, bool bGround);

    /** Draws the details of the selection, Width pixels wide */
    void DrawDetails(float Width, float Height);

    /** Draws the selection's type, its name, the lines about it and where it is */
    void DrawDetailsHeader(const FContentDetailsView& Details);

    /** Draws Rename, Duplicate, Move and Delete */
    void DrawAssetButtons(const FContentDetailsView& Details);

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
    FContentBrowserData Data;

    /** What was dropped on a folder: an asset's id, or a folder's path */
    FString Dropped;

    /** The folder it was dropped on; empty when nothing was */
    FString DroppedInto;

    /** True when it is a folder */
    bool bDroppedFolder = false;
};
