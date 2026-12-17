#pragma once

#include "Commands/MCommandArguments.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "CoreMinimal.h"

// The steps that the Content Browser's source files share
class FContentBrowserSteps final
{
public: // Functions
    FContentBrowserSteps() = delete;

    /** The user setting that keeps the width of the folders */
    static constexpr FStringView FoldersWidthSetting = "editor.ContentBrowser.FoldersWidth";

    /** The user setting that keeps the width of the details */
    static constexpr FStringView DetailsWidthSetting = "editor.ContentBrowser.DetailsWidth";

    /** The user setting that keeps how big the tiles are */
    static constexpr FStringView TilesSetting = "editor.ContentBrowser.Tiles";

    /** The folder of the project's own assets; a module's are in a folder named like the module */
    static constexpr FStringView ProjectRoot = "Content";

    /** The folder of Entry, such as Content/Sprites or Blockout/Shapes: the directory of its file, or for a scene or a
     *  prefab the directory of its folder */
    [[nodiscard]] static FString GetFolderOf(class MEditor& Editor, const FAssetEntry& Entry);

    /** True when the folder Path is Folder or under it */
    [[nodiscard]] static bool IsInFolder(FStringView Path, FStringView Folder);

    // The folders and the tiles

    /** Finds the folders and the tiles again when a scan, the folder, the search or the filters changed */
    static void Refresh(FContentBrowserData& Data, class MEditor& Editor);

    /** Shows and selects nothing that a scan no longer found */
    static void ForgetWhatIsGone(FContentBrowserData& Data, class MEditor& Editor);

    /** True when there is a folder at Path, whatever its capitals */
    [[nodiscard]] static bool HasFolder(const FContentBrowserData& Data, FStringView Path);

    /** Every folder with how many assets are in and under it, sorted by path: Content, then a root for each module with content */
    [[nodiscard]] static TArray<FContentFolderView> GatherFolders(class MEditor& Editor);

    /** The folder at Path with no assets counted yet */
    [[nodiscard]] static FContentFolderView MakeFolderView(const FString& Path);

    /** Adds to Folders every folder under Directory, whose path is Path, also those that hold no asset */
    static void AddFoldersIn(
        class MEditor& Editor, FStringView Directory, const FString& Path, TArray<FContentFolderView>& Folders);

    /** The tiles that the folder, the search and the filters of Data ask for */
    [[nodiscard]] static TArray<FContentTileView> GatherTiles(const FContentBrowserData& Data, class MEditor& Editor);

    // The place and the selection

    /** How many places Back keeps */
    static constexpr int32 MaxPlaces = 50;

    /** The place shown now: the folder, the search, the filters and the selected asset */
    [[nodiscard]] static FContentPlace GetPlace(const FContentBrowserData& Data);

    /** Shows Place without recording a step: its folder and its asset selected, scrolled to when bReveal */
    static void Show(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal);

    /** Selects Assets, or the folder Folder, with Primary as the one clicked last; what was being done to the old
     *  selection ends */
    static void SetSelection(FContentBrowserData& Data, TArray<FAssetId> Assets, FAssetId Primary, const FString& Folder = FString());

    /** The ids of the selected assets with commas between, as the asset commands take them, or the selected folder */
    [[nodiscard]] static FString GetSelectionText(const FContentBrowserData& Data);

    /** The assets that the selection stands for: the selected ones, or every one in the selected folder */
    [[nodiscard]] static TArray<FAssetId> GetTargets(const FContentBrowserData& Data, class MEditor& Editor);

    /** Opens the asset Entry through asset.open; no text to show, or why it failed */
    [[nodiscard]] static TResult<FString> OpenAsset(class MEditor& Editor, const FAssetEntry& Entry);

    /** Runs an action of the filter or the More menu; Value names the type for a filter */
    static void RunViewAction(FContentBrowserData& Data, class MEditor& Editor, EContentAction Action, FStringView Value);

    // Changes. Each gives the text to show, empty for none, or why it failed

    /** Runs the command Id with Arguments; the references are found again after it */
    [[nodiscard]] static TResult<FCommandResult> RunCommand(
        FContentBrowserData& Data, class MEditor& Editor, FStringView Id, const MCommandArguments& Arguments);

    /** Imports Files into the shown folder, or into Content when a module's shows. A file whose name is there already
     *  takes that asset's place, and with Replacing the one file takes its place. A notice says what happened, with the
     *  next step as its button */
    [[nodiscard]] static TResult<FString> ImportFiles(
        FContentBrowserData& Data, class MEditor& Editor, const TArray<FString>& Files, FAssetId Replacing);

    /** Fails when the selection, or a part of it, belongs to a module, whose files cannot change */
    [[nodiscard]] static TResult<void> CheckCanChange(const FContentBrowserData& Data, class MEditor& Editor);

    /** Starts typing the selection's name, in its tile, which comes into view */
    [[nodiscard]] static TResult<FString> StartRename(FContentBrowserData& Data, class MEditor& Editor);

    /** Copies the assets Ids into Folder, or beside themselves when it is empty, and selects the copy */
    [[nodiscard]] static TResult<FString> Duplicate(
        FContentBrowserData& Data, class MEditor& Editor, FStringView Ids, FStringView Folder);

    /** Puts the selected assets on the clipboard, to copy or with bCut to move */
    static void Copy(FContentBrowserData& Data, bool bCut);

    /** Copies or moves the clipboard's assets into the shown folder */
    [[nodiscard]] static TResult<FString> Paste(FContentBrowserData& Data, class MEditor& Editor);

    /** Deletes the selection, after a question when something outside it would break */
    [[nodiscard]] static TResult<FString> Delete(FContentBrowserData& Data, class MEditor& Editor);

    /** Makes a folder in the shown one and starts typing its name */
    [[nodiscard]] static TResult<FString> MakeFolder(FContentBrowserData& Data, class MEditor& Editor);

    /** Takes back the latest change of files, or with bRedo makes it again, and shows what it was about */
    [[nodiscard]] static TResult<FString> Undo(FContentBrowserData& Data, class MEditor& Editor, bool bRedo);

    /** Shows the selection, or the shown folder, in the file manager */
    [[nodiscard]] static TResult<FString> ShowInFileManager(const FContentBrowserData& Data, class MEditor& Editor);

    /** Moves the assets Ids, with commas between, into Folder */
    [[nodiscard]] static TResult<FString> MoveAssets(
        FContentBrowserData& Data, class MEditor& Editor, FStringView Ids, FStringView Folder);

    /** Moves the folder at Path to To, and follows it when it is shown or selected */
    [[nodiscard]] static TResult<FString> MoveFolder(
        FContentBrowserData& Data, class MEditor& Editor, const FString& Path, const FString& To);

    // The details

    /** Finds what points at the selection and what it points at, when either may have changed */
    static void RefreshReferences(FContentBrowserData& Data, class MEditor& Editor);

    /** The line that says how many of each type Ids are, such as "2 Texture, 1 Mesh" */
    [[nodiscard]] static FString DescribeMany(class MEditor& Editor, const TArray<FAssetId>& Ids);

    /** A line about Entry for people, such as "32 × 48 px" or "14 object files" */
    [[nodiscard]] static FString Describe(class MEditor& Editor, const FAssetEntry& Entry);

    /**
     * The lines about the mesh Id: what its file holds, then its collision, levels of detail and warnings; asks for its
     * data while it is not read
     */
    static void ReadMeshInfo(FContentBrowserData& Data, class MEditor& Editor, FAssetId Id);
};
