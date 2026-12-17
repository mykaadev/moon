#pragma once

#include "ContentBrowserPanel/Data/FContentBrowserData.h"
#include "CoreMinimal.h"
#include "Menus/Data/FMenuItem.h"
#include "Menus/Library/FMenus.h"
#include "World/MEntity.h"

// The Content Browser's library: the project's Content folder and its modules' as a breadcrumb, folders and tiles; the
// selection, which is assets or one folder, with its references; and everything done to it, each through an asset or a
// folder command, so asset.undo takes it back. Also the browser's columns and view options
class FContentBrowser final
{
public: // Functions
    FContentBrowser() = delete;

    /** Reads the columns and view options from the settings into Data */
    static void Start(FContentBrowserData& Data, class MEditor& Editor);

    /** Removes the settings */
    static void Stop(class MEditor& Editor);

    /** Each frame, before drawing: finds the folders and tiles again after a scan, and forgets what is gone */
    static void Update(FContentBrowserData& Data, class MEditor& Editor);

    /** Brings the files picked in the dialog or dropped on the window into the shown folder, whether the panel shows or not */
    [[nodiscard]] static TResult<FString> TakeFiles(FContentBrowserData& Data, class MEditor& Editor);

    /** Shows the folder of the asset Id, selects it and scrolls to it, as a step Back can undo */
    static void BrowseTo(FContentBrowserData& Data, class MEditor& Editor, FAssetId Id);

    // The bar

    /** The breadcrumb: Content or the shown module, then each folder down to the shown one */
    [[nodiscard]] static TArray<FContentCrumbView> GetCrumbs(const FContentBrowserData& Data);

    /** Shows the folder at Path, as a step Back can undo */
    static void ShowFolder(FContentBrowserData& Data, FStringView Path);

    /** Shows Place with its asset selected, scrolled to when bReveal; a new place is a step Back can undo */
    static void ShowPlace(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal = true);

    /** True when Back has a place to return to */
    [[nodiscard]] static bool CanGoBack(const FContentBrowserData& Data) { return !Data.BackPlaces.IsEmpty(); }

    /** True when Forward has a place to return to */
    [[nodiscard]] static bool CanGoForward(const FContentBrowserData& Data) { return !Data.ForwardPlaces.IsEmpty(); }

    /** Returns to the place shown before the last step */
    static void GoBack(FContentBrowserData& Data);

    /** Returns to the place Back left */
    static void GoForward(FContentBrowserData& Data);

    /** The filter menu: a check for each type the project has, with its count, then Clear Filters while one is on */
    [[nodiscard]] static TArray<FMenuItem> BuildFilterMenu(const FContentBrowserData& Data, class MEditor& Editor);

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

    /** Opens the dialog that picks files to import, or the one file that takes the place of Replacing */
    static void Import(FContentBrowserData& Data, class MEditor& Editor, FAssetId Replacing = FAssetId());

    /** The ⋯ menu: the tile size */
    [[nodiscard]] static TArray<FMenuItem> BuildMoreMenu(const FContentBrowserData& Data);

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

    /** The folders, as a tree in path order */
    [[nodiscard]] static const TArray<FContentFolderView>& GetFolders(const FContentBrowserData& Data) { return Data.Folders; }

    /** The tiles: what is right in the shown folder, or everything under it that a search or a filter finds */
    [[nodiscard]] static const TArray<FContentTileView>& GetTiles(const FContentBrowserData& Data) { return Data.Tiles; }

    /** The picture of the asset of Tile, loading what it needs once; asked only for tiles that can be seen */
    [[nodiscard]] static FAssetThumbnailView GetPicture(class MEditor& Editor, const FContentTileView& Tile);

    /** The line that names Tile in its tooltip */
    [[nodiscard]] static FString GetTooltip(class MEditor& Editor, const FContentTileView& Tile);

    /** The narrowest a tile may be, in pixels before scaling */
    [[nodiscard]] static float GetTileMinWidth(const FContentBrowserData& Data);

    /** A tile picture's height, in pixels before scaling */
    [[nodiscard]] static float GetPictureHeight(const FContentBrowserData& Data);

    /** What the tiles say when none shows */
    [[nodiscard]] static FStringView GetNoTilesText(const FContentBrowserData& Data, class MEditor& Editor);

    /** True once for the selected tile after a jump to it, so the tiles scroll it into view */
    [[nodiscard]] static bool TakeReveal(FContentBrowserData& Data, const FContentTileView& Tile);

    /** True once for the shown folder after it changes, so the folders scroll it into view */
    [[nodiscard]] static bool TakeRevealFolder(FContentBrowserData& Data, const FContentFolderView& Folder);

    // The selection

    /** True when Tile is selected */
    [[nodiscard]] static bool IsSelected(const FContentBrowserData& Data, const FContentTileView& Tile);

    /** True when Tile waits to be moved by a paste */
    [[nodiscard]] static bool IsCut(const FContentBrowserData& Data, const FContentTileView& Tile);

    /** A press on a tile: selects it, with bCtrl adds it or takes it away, with bShift selects up to it. One of several
     *  selected stays so until Release, as a drag may follow */
    static void Press(FContentBrowserData& Data, const FContentTileView& Tile, bool bCtrl, bool bShift);

    /** The button went up over Tile without a drag: it is selected alone if it was pressed among several */
    static void Release(FContentBrowserData& Data, const FContentTileView& Tile);

    /** A drag of a tile began, so its release selects nothing */
    static void BeginDrag(FContentBrowserData& Data) { Data.Pressed = FAssetId(); }

    /** A right click on a tile selects it, before its menu, unless it is selected already */
    static void RightClick(FContentBrowserData& Data, const FContentTileView& Tile);

    /** Selects the folder at Path */
    static void SelectFolder(FContentBrowserData& Data, FStringView Path);

    /** Selects every asset whose tile shows */
    static void SelectAll(FContentBrowserData& Data);

    /** Selects nothing */
    static void ClearSelection(FContentBrowserData& Data);

    /** Opens what Tile shows: goes into a folder, or opens an asset; no text to show, or why it failed */
    [[nodiscard]] static TResult<FString> Open(FContentBrowserData& Data, class MEditor& Editor, const FContentTileView& Tile);

    /** Opens the asset Id, as a double click or Enter on its tile does, through asset.open; no text to show, or why it failed */
    [[nodiscard]] static TResult<FString> Open(class MEditor& Editor, FAssetId Id);

    /** The menu of the selection, or with bGround of the empty room between the tiles */
    [[nodiscard]] static TArray<FMenuItem> BuildAssetMenu(const FContentBrowserData& Data, class MEditor& Editor, bool bGround = false);

    /** Runs what was chosen in a menu; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunMenuItem(FContentBrowserData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** The keys that the panel keeps from the scene while it has the keyboard */
    [[nodiscard]] static TArray<FContentKeyView> GetKeys(class MEditor& Editor);

    // Changes

    /** Does Action to the selection, or to the shown folder when it needs none; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> Run(FContentBrowserData& Data, class MEditor& Editor, EContentAction Action);

    /** What is selected: its type, name and path, what uses it and what it uses, and the question before a delete */
    [[nodiscard]] static FContentDetailsView GetDetails(FContentBrowserData& Data, class MEditor& Editor);

    /** True while the name of Tile is typed */
    [[nodiscard]] static bool IsRenaming(const FContentBrowserData& Data, const FContentTileView& Tile);

    /** True once after a rename starts, so its field takes the keyboard */
    [[nodiscard]] static bool TakeRenameFocus(FContentBrowserData& Data);

    /** The name being typed */
    [[nodiscard]] static const FString& GetDraft(const FContentBrowserData& Data) { return Data.Draft; }

    /** Keeps the typed name */
    static void SetDraft(FContentBrowserData& Data, FStringView Text) { Data.Draft = FString(Text); }

    /** Ends typing: with bSubmitted the asset or the folder takes the name. A name that cannot be stays typed, and the
     *  text says why */
    [[nodiscard]] static TResult<FString> EndRename(FContentBrowserData& Data, class MEditor& Editor, bool bSubmitted);

    /** The folders the selection can move to */
    [[nodiscard]] static TArray<FContentMoveChoiceView> GetMoveChoices(const FContentBrowserData& Data, class MEditor& Editor);

    /** The typed folder to move to */
    [[nodiscard]] static const FString& GetMoveTarget(const FContentBrowserData& Data) { return Data.MoveTarget; }

    /** Keeps the typed folder */
    static void SetMoveTarget(FContentBrowserData& Data, FStringView Text) { Data.MoveTarget = FString(Text); }

    /** Moves the selection into Folder */
    [[nodiscard]] static TResult<FString> MoveTo(FContentBrowserData& Data, class MEditor& Editor, FStringView Folder);

    /** Moves the asset whose id Payload is into Folder, with the rest of the selection when it is a part of it */
    [[nodiscard]] static TResult<FString> DropAsset(
        FContentBrowserData& Data, class MEditor& Editor, FStringView Payload, FStringView Folder);

    /** Moves the folder at Payload into Folder */
    [[nodiscard]] static TResult<FString> DropFolder(
        FContentBrowserData& Data, class MEditor& Editor, FStringView Payload, FStringView Folder);

    /** Deletes the selection, whatever breaks */
    [[nodiscard]] static TResult<FString> ConfirmDelete(FContentBrowserData& Data, class MEditor& Editor);

    /** Takes the delete question back */
    static void CancelDelete(FContentBrowserData& Data) { Data.bConfirmingDelete = false; }

private: // Functions
    /** Adds what opens and places the asset Entry to its menu; WhyNot says why it cannot open */
    static void AddOpenItems(TArray<FMenuItem>& Items, class MEditor& Editor, const struct FAssetEntry& Entry, bool bCanChange, FStringView WhyNot);
};
