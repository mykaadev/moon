#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "ContentBrowserPanel/Data/FContentBrowserData.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// The Content Browser's library: the project's Content folder as a breadcrumb, kind chips,
// folders and tiles; the selected asset's identity and references; and everything done to
// assets, each through an asset command. Also the browser's columns and view options
class FContentBrowser final
{
public: // Functions
    FContentBrowser() = delete;

    /** The id of the panel */
    static constexpr FStringView PanelId = "Assets.ContentBrowser";

    /** Reads the columns and view options from the settings into Data */
    static void Start(FContentBrowserData& Data, class MEditor& Editor);

    /** Removes the settings, and lets the pictures and sounds go */
    static void Stop(FContentBrowserData& Data, class MEditor& Editor);

    /** Each frame, before drawing: forgets a selected asset that is gone, and imports a file the dialog picked */
    [[nodiscard]] static FRunResult Update(FContentBrowserData& Data, class MEditor& Editor);

    /** Shows the folder of the asset Id, selects it and scrolls to it, as a step Back can undo */
    static void BrowseTo(FContentBrowserData& Data, class MEditor& Editor, FAssetId Id);

    /** The asset Browse to Asset shows for Entity: the prefab it is part of, else its mesh, sprite or flipbook; none without one */
    [[nodiscard]] static FAssetId FindAssetOf(MEntity Entity);

    // The bar

    /** The breadcrumb: Content, then each folder down to the shown one */
    [[nodiscard]] static TArray<FContentCrumbView> GetCrumbs(const FContentBrowserData& Data);

    /** Shows the folder at Path, as a step Back can undo */
    static void ShowFolder(FContentBrowserData& Data, FStringView Path);

    /** Shows Place with its asset selected and scrolled to; a new place is a step Back can undo */
    static void ShowPlace(FContentBrowserData& Data, const FContentPlace& Place);

    /** True when Back has a place to return to */
    [[nodiscard]] static bool CanGoBack(const FContentBrowserData& Data) { return !Data.BackPlaces.IsEmpty(); }

    /** True when Forward has a place to return to */
    [[nodiscard]] static bool CanGoForward(const FContentBrowserData& Data) { return !Data.ForwardPlaces.IsEmpty(); }

    /** Returns to the place shown before the last step */
    static void GoBack(FContentBrowserData& Data);

    /** Returns to the place Back left */
    static void GoForward(FContentBrowserData& Data);

    /** The kind chips: each chosen kind the project has, or only the filters on while the row is hidden */
    [[nodiscard]] static TArray<FContentTypeChipView> GetTypeChips(const FContentBrowserData& Data, class MEditor& Editor);

    /** Turns the chip's filter on or off */
    static void ChooseType(FContentBrowserData& Data, const FContentTypeChipView& Chip);

    /** True when the row of filter chips shows: while filters are on in the view menu, or while a filter is on */
    [[nodiscard]] static bool IsFilterRowShown(const FContentBrowserData& Data) { return Data.bShowFilters || !Data.TypeFilters.IsEmpty(); }

    /** Turns every filter off */
    static void ClearFilters(FContentBrowserData& Data) { Data.TypeFilters.SetNum(0); }

    /** True when a type filter is on */
    [[nodiscard]] static bool HasFilters(const FContentBrowserData& Data) { return !Data.TypeFilters.IsEmpty(); }

    /** The text that the shown names or ids must contain */
    [[nodiscard]] static const FString& GetSearch(const FContentBrowserData& Data) { return Data.Search; }

    /** Keeps the typed search */
    static void SetSearch(FContentBrowserData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** True when a file can be imported now */
    [[nodiscard]] static bool CanImport(const FContentBrowserData& Data, class MEditor& Editor);

    /** What Import… says about where the file goes */
    [[nodiscard]] static FString GetImportTooltip(const FContentBrowserData& Data);

    /** Opens the dialog that picks a file to import */
    static void Import(FContentBrowserData& Data, class MEditor& Editor);

    /** The view options menu: folder rows and tile sizes */
    [[nodiscard]] static TArray<FMenuItem> BuildViewMenu(const FContentBrowserData& Data);

    // The columns

    /** The width the user gave the folders, in pixels before scaling */
    [[nodiscard]] static float GetFoldersWidth(const FContentBrowserData& Data) { return Data.FoldersWidth; }

    /** The width the user gave the details, in pixels before scaling */
    [[nodiscard]] static float GetDetailsWidth(const FContentBrowserData& Data) { return Data.DetailsWidth; }

    /** Keeps the folders' new width, in pixels before scaling, while it is dragged; with bDone, saves it for the next run */
    static void SetFoldersWidth(FContentBrowserData& Data, class MEditor& Editor, float Width, bool bDone);

    /** Keeps the details' new width, in pixels before scaling, while it is dragged; with bDone, saves it for the next run */
    static void SetDetailsWidth(FContentBrowserData& Data, class MEditor& Editor, float Width, bool bDone);

    // The folders and the tiles

    /** The folders, as a tree in path order, with the shown one marked */
    [[nodiscard]] static TArray<FContentFolderView> GetFolders(const FContentBrowserData& Data, class MEditor& Editor);

    /** How tall a folder row is, in pixels before scaling */
    [[nodiscard]] static float GetFolderRowHeight(const FContentBrowserData& Data);

    /** The tiles of the assets that pass the folder and the filters, loading the pictures they need */
    [[nodiscard]] static TArray<FContentTileView> GetTiles(FContentBrowserData& Data, class MEditor& Editor);

    /** The narrowest a tile may be, in pixels before scaling */
    [[nodiscard]] static float GetTileMinWidth(const FContentBrowserData& Data);

    /** A tile picture's height, in pixels before scaling */
    [[nodiscard]] static float GetPictureHeight(const FContentBrowserData& Data);

    /** What the tiles say when none shows */
    [[nodiscard]] static FStringView GetNoTilesText(class MEditor& Editor);

    /** A click on a tile selects its asset; a right click too, before its menu */
    static void Select(FContentBrowserData& Data, FAssetId Id);

    /** True once for the selected tile after a jump to it, so the tiles scroll it into view */
    [[nodiscard]] static bool TakeReveal(FContentBrowserData& Data, const FContentTileView& Tile);

    /**
     * A double click on a tile: places a texture as a sprite, views a mesh in the Asset Viewer, edits a prefab, plays a
     * sound, opens a scene
     */
    [[nodiscard]] static FRunResult Open(FContentBrowserData& Data, class MEditor& Editor, FAssetId Id);

    /** The menu of the selected asset */
    [[nodiscard]] static TArray<FMenuItem> BuildAssetMenu(const FContentBrowserData& Data, class MEditor& Editor);

    /** Runs what was chosen in the asset menu or the view menu */
    [[nodiscard]] static FRunResult RunMenuItem(FContentBrowserData& Data, class MEditor& Editor, const FMenuItem& Item);

    // The selected asset

    /** Its identity, what was said about the last change, its rename and delete, and what points at it and what it points at */
    [[nodiscard]] static FContentDetailsView GetDetails(FContentBrowserData& Data, class MEditor& Editor);

    /** Starts typing a new name for the asset */
    static void StartRename(FContentBrowserData& Data, class MEditor& Editor);

    /** Keeps the typed name */
    static void SetDraft(FContentBrowserData& Data, FStringView Text);

    /** Renames the asset to the typed name */
    static void ConfirmRename(FContentBrowserData& Data, class MEditor& Editor);

    /** Stops typing a new name */
    static void CancelRename(FContentBrowserData& Data) { Data.bRenaming = false; }

    /** Duplicates the asset */
    static void Duplicate(FContentBrowserData& Data, class MEditor& Editor);

    /** Starts choosing where to move the asset: the typed folder starts as its own */
    static void StartMove(FContentBrowserData& Data, class MEditor& Editor);

    /** The folders the asset can move to */
    [[nodiscard]] static TArray<FContentMoveChoiceView> GetMoveChoices(const FContentBrowserData& Data, class MEditor& Editor);

    /** The typed folder to move to */
    [[nodiscard]] static const FString& GetMoveTarget(const FContentBrowserData& Data) { return Data.MoveTarget; }

    /** Keeps the typed folder */
    static void SetMoveTarget(FContentBrowserData& Data, FStringView Text) { Data.MoveTarget = FString(Text); }

    /** Moves the asset into Folder */
    static void MoveTo(FContentBrowserData& Data, class MEditor& Editor, FStringView Folder);

    /** Asks before deleting the asset */
    static void AskDelete(FContentBrowserData& Data);

    /** Deletes the asset */
    static void ConfirmDelete(FContentBrowserData& Data, class MEditor& Editor);

    /** Takes the delete question back */
    static void CancelDelete(FContentBrowserData& Data) { Data.bConfirmingDelete = false; }

    /** Puts the asset's id on the clipboard */
    [[nodiscard]] static FRunResult CopyId(const FContentBrowserData& Data);

    /** Selects the asset Id, one that the selected one points at */
    static void SelectDependency(FContentBrowserData& Data, FAssetId Id) { Data.Selected = Id; }
};
