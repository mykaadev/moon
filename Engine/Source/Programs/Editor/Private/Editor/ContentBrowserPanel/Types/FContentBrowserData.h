#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Core/CoreMinimal.h"
#include "Editor/ContentBrowserPanel/Types/ContentBrowserPanelTypes.h"
#include "EditorFramework/EditorSettings/Types/EditorSettingsTypes.h"
#include "Platform/Objects/MFileDialog.h"
#include "UI/Types/FUIStyle.h"

// The Content Browser's state
struct FContentBrowserData final
{
    /** The shown folder: Content or a module, or a folder in it, such as Content/Sprites */
    FString Folder = FString("Content");

    /** The types shown, or every type when empty */
    TArray<FName> TypeFilters;

    /** Text that the shown names or ids must contain */
    FString Search;

    /** The asset clicked last, whose details show; one of SelectedAssets, or not valid */
    FAssetId Selected;

    /** Every selected asset */
    TArray<FAssetId> SelectedAssets;

    /** The same assets, to ask for one of many; LContentBrowserStepsLibrary::SetSelection sets both */
    TSet<FAssetId> SelectedSet;

    /** The selected folder, such as Content/Sprites; empty while assets or nothing are selected */
    FString SelectedFolder;

    /** Where a range of tiles starts: the tile clicked last without Shift */
    FAssetId RangeStart;

    /** The selected tile pressed last, which is alone once the button goes up without a drag */
    FAssetId Pressed;

    /** The folders, as a tree in path order */
    TArray<FContentFolderView> Folders;

    /** The registry's scan count that the folders were found at */
    uint64 FoldersAt = UINT64_MAX;

    /** The tiles of the shown folder, or of the search */
    TArray<FContentTileView> Tiles;

    /** What the tiles were made for */
    FContentTilesKey TilesOf;

    /** The places Back returns to, the latest last */
    TArray<FContentPlace> BackPlaces;

    /** The places Forward returns to, the latest last */
    TArray<FContentPlace> ForwardPlaces;

    /** True until the tiles scroll the selected asset into view, after a jump to it */
    bool bRevealSelected = false;

    /** True until the folders scroll the shown one into view, after it changes */
    bool bRevealFolder = false;

    /** What uses the selection from outside it */
    FAssetUsers Users;

    /** What the selected asset points at */
    TArray<FAssetId> Dependencies;

    /** A line about the selected asset */
    FString Info;

    /** The selected assets that the references and the lines were found for */
    TArray<FAssetId> ReferencesOf;

    /** The selected folder that they were found for */
    FString ReferencesOfFolder;

    /** The change count they were found at; the largest value finds them again */
    uint64 ReferencesAt = UINT64_MAX;

    /** The change count of the project's files they were found at */
    uint64 ReferencesAtFiles = 0;

    /** A second line about the selected asset, empty when it has nothing to add */
    FString InfoMore;

    /** The warnings the second line's tooltip lists, one per line */
    FString InfoWarnings;

    /** True while the selected asset is still being read, so its lines are remade each frame */
    bool bInfoPending = false;

    /** True while the selected tile's name is typed */
    bool bRenaming = false;

    /** True until the name's field has the keyboard */
    bool bFocusRename = false;


    /** True while a delete that breaks references waits for a yes */
    bool bConfirmingDelete = false;

    /** The folder typed in the Move menu */
    FString MoveTarget;

    /** True when the Move menu opens next */
    bool bOpenMoveMenu = false;

    /** The clipboard's text while it holds assets to move; pasting any other text copies */
    FString CutText;

    /** The dialog that picks files to import */
    MFileDialog ImportDialog;

    /** The asset that the file picked in the dialog takes the place of; not valid for new ones */
    FAssetId Replacing;

    /** The width of the folders, in pixels before scaling */
    float FoldersWidth = 0.0f;

    /** The width of the details, in pixels before scaling */
    float DetailsWidth = 0.0f;

    /** How big the tiles are */
    EContentTileSize TileSize = EContentTileSize::Medium;
};
