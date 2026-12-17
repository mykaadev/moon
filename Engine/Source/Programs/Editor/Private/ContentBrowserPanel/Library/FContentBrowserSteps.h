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

    /** The folders that hold assets, with their counts, sorted by path: Content, then a root for each module with content */
    [[nodiscard]] static TArray<FContentFolderView> GatherFolders(class MEditor& Editor);

    /** How many places Back keeps */
    static constexpr int32 MaxPlaces = 50;

    /** Forgets what was being done to the asset, when another one is selected */
    static void ResetSelectionState(FContentBrowserData& Data);

    /** The place shown now: the folder and the selected asset */
    [[nodiscard]] static FContentPlace GetPlace(const FContentBrowserData& Data);

    /** Shows Place without recording a step: its folder and its asset selected, scrolled to when bReveal */
    static void Show(FContentBrowserData& Data, const FContentPlace& Place, bool bReveal);

    /** Runs an action of the asset menu on the selected asset; no text to show, or why it failed */
    [[nodiscard]] static TResult<FString> RunAssetAction(FContentBrowserData& Data, class MEditor& Editor, EContentAction Action);

    /** Runs an action of the filter or ⋯ menu; Value names the type for a filter */
    static void RunViewAction(FContentBrowserData& Data, class MEditor& Editor, EContentAction Action, FStringView Value);

    /** Opens the asset Entry through asset.open; no text to show, or why it failed */
    [[nodiscard]] static TResult<FString> OpenAsset(class MEditor& Editor, const FAssetEntry& Entry);

    /** Runs the asset command Id on the selected asset with Arguments; keeps its message as the note. Gives the asset that
     *  the command made, if any */
    static FAssetId RunOnSelected(FContentBrowserData& Data, class MEditor& Editor, FStringView Id, MCommandArguments Arguments);

    /** A line about Entry for people, such as "32 × 48 px" or "14 object files" */
    [[nodiscard]] static FString Describe(class MEditor& Editor, const FAssetEntry& Entry);

    /** Finds what points at the selected asset and what it points at, when either may have changed */
    static void RefreshReferences(FContentBrowserData& Data, class MEditor& Editor);

    /**
     * The lines about the mesh Id: what its file holds, then its collision, levels of detail and warnings; asks for its
     * data while it is not read
     */
    static void ReadMeshInfo(FContentBrowserData& Data, class MEditor& Editor, FAssetId Id);
};
