#pragma once

#include "Commands/MCommandArguments.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "CoreMinimal.h"

class MEditor;

// The steps that the Content Browser's source files share
class FContentBrowserSteps final
{
public: // Constants
    /** The user setting that keeps the width of the folders */
    static constexpr FStringView FoldersWidthSetting = "editor.ContentBrowser.FoldersWidth";

    /** The user setting that keeps the width of the details */
    static constexpr FStringView DetailsWidthSetting = "editor.ContentBrowser.DetailsWidth";

    /** The user setting that keeps how tall the folder rows are */
    static constexpr FStringView RowsSetting = "editor.ContentBrowser.Rows";

    /** The user setting that keeps how big the tiles are */
    static constexpr FStringView TilesSetting = "editor.ContentBrowser.Tiles";

    /** The user setting that keeps whether the row of filter chips shows */
    static constexpr FStringView FiltersSetting = "editor.ContentBrowser.Filters";

    /** The user setting that keeps which kinds have a filter chip */
    static constexpr FStringView FilterChipsSetting = "editor.ContentBrowser.FilterChips";

    /** Every kind of asset, in the order of the filter chips */
    static constexpr EAssetType ContentTypes[] = {EAssetType::Scene, EAssetType::Prefab, EAssetType::Texture, EAssetType::Flipbook, EAssetType::Sound, EAssetType::Font, EAssetType::Data, EAssetType::InputActions, EAssetType::Widget, EAssetType::Style, EAssetType::Mesh};

public: // Functions
    FContentBrowserSteps() = delete;

    /** The folder of Entry in Content: the directory of its file, or for a scene or a prefab the directory of its folder */
    [[nodiscard]] static FString GetFolderOf(MEditor& Editor, const FAssetEntry& Entry);

    /** The folders of Content that hold assets, with their counts, sorted by path */
    [[nodiscard]] static TArray<FContentFolderView> GatherFolders(MEditor& Editor);

    /** What a double click on a tile of the kind Type does, for its tooltip; empty when it does nothing */
    [[nodiscard]] static FStringView GetOpenHint(EAssetType Type);

    /** Forgets what was being done to the asset, when another one is selected */
    static void ResetSelectionState(FContentBrowserData& Data);

    /** An item of the browser's own */
    [[nodiscard]] static FMenuItem Action(FStringView Label, EContentAction Action, bool bEnabled = true, bool bChecked = false, FStringView Tooltip = {});

    /** Runs an action of the asset menu on the selected asset */
    [[nodiscard]] static FMenus::FRunResult RunAssetAction(FContentBrowserData& Data, MEditor& Editor, EContentAction Action);

    /** Runs an action of the view menu; Value names the kind for a filter chip */
    static void RunViewAction(FContentBrowserData& Data, MEditor& Editor, EContentAction Action, FStringView Value);

    /** Gives the kind Type a filter chip, or takes its chip and its filter away, and saves the chips */
    static void ToggleFilterChip(FContentBrowserData& Data, MEditor& Editor, EAssetType Type);

    /** Opens the asset Entry in the Asset Viewer, through asset.view; a failure is the note */
    [[nodiscard]] static FMenus::FRunResult ViewAsset(MEditor& Editor, const FAssetEntry& Entry);

    /** Opens the prefab Entry in a tab of its own, through prefab.edit */
    static void EditPrefab(MEditor& Editor, const FAssetEntry& Entry);

    /** Plays the sound Entry once, ending the one heard before */
    [[nodiscard]] static FMenus::FRunResult PlaySound(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry);

    /** Opens the scene Entry, asking first when work would be lost */
    static void OpenScene(MEditor& Editor, const FAssetEntry& Entry);

    /** Opens Path with the system's program for it */
    [[nodiscard]] static FMenus::FRunResult OpenWithSystem(FStringView Path);

    /** Runs the asset command Id on the selected asset with Arguments; keeps its message as the note */
    static void RunOnSelected(FContentBrowserData& Data, MEditor& Editor, FStringView Id, MCommandArguments Arguments);

    /** The tone of a kind of asset */
    [[nodiscard]] static EUITone GetTone(EAssetType Type);

    /** A line about Entry for people, such as "32 × 48 px" or "14 object files" */
    [[nodiscard]] static FString Describe(MEditor& Editor, const FAssetEntry& Entry);

    /** Finds what points at the selected asset and what it points at, when either may have changed */
    static void RefreshReferences(FContentBrowserData& Data, MEditor& Editor);

    /** The lines about the mesh Id: what its file holds, then its collision, levels of detail and warnings; asks for its data while it is not read */
    static void ReadMeshInfo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id);

    /** Count with a comma between each group of three digits, such as "12,480" */
    [[nodiscard]] static FString GroupDigits(int32 Count);
};
