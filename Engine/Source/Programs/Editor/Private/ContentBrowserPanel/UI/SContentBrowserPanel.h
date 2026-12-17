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

    /** Shows the folder of the asset Id and selects it */
    void BrowseTo(FAssetId Id);

    /** The selected asset; not valid when none is */
    [[nodiscard]] FAssetId GetSelected() const { return Data.Selected; }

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

    /** Draws the tiles of the assets that pass the folder and the filters */
    void DrawTiles(float Width, float Height);

    /** Draws one tile, Width pixels wide; true when it was double-clicked */
    [[nodiscard]] bool DrawTile(const FContentTileView& Tile, float Width);

    /** Draws the details of the selected asset, Width pixels wide */
    void DrawDetails(float Width, float Height);

    /** Draws the selected asset's type, its name or the field that renames it, and the lines about it */
    void DrawDetailsHeader(const FContentDetailsView& Details);

    /** Draws where the asset is and the last command's note */
    void DrawIdentity(const FContentDetailsView& Details);

    /** Draws Rename, Duplicate, Move… and Delete, or the rename's buttons while it is typed */
    void DrawAssetButtons(const FContentDetailsView& Details);

    /** Draws what points at the asset and what it points at */
    void DrawReferences(const FContentDetailsView& Details);

    /** Draws the Move… menu */
    void DrawMoveMenu();

    /** Draws the question before a delete, with the references that will break */
    void DrawDeleteConfirm(const FContentDetailsView& Details);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The browser's state */
    FContentBrowserData Data;

    /** True when a tile was right-clicked, until its menu opens */
    bool bOpenAssetMenu = false;
};
