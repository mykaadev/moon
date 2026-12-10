#pragma once

#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "Audio/MAudio.h"
#include "Commands/Library/FAssetCommands.h"
#include "ContentBrowserPanel/ContentBrowserPanelTypes.h"
#include "CoreMinimal.h"
#include "Platform/MFileDialog.h"
#include "UI/Data/FUIStyle.h"

// The Content Browser's state
struct FContentBrowserData final
{
    /** The shown folder in Content; empty for Content itself */
    FString Folder{};

    /** The kinds shown, or every kind when empty */
    TArray<EAssetType> TypeFilters{};

    /** Text that the shown names or ids must contain */
    FString Search{};

    /** True while the row of filter chips shows */
    bool bShowFilters = false;

    /** The kinds that have a chip in the filter row */
    TArray<EAssetType> FilterChips{};

    /** The selected asset */
    FAssetId Selected{};

    /** The places Back returns to, the latest last */
    TArray<FContentPlace> BackPlaces{};

    /** The places Forward returns to, the latest last */
    TArray<FContentPlace> ForwardPlaces{};

    /** True until the tiles scroll the selected asset into view, after a jump to it */
    bool bRevealSelected = false;

    /** The sound being heard */
    FSoundHandle Hearing{};

    /** What points at the selected asset */
    TArray<FAssetReference> References{};

    /** What the selected asset points at */
    TArray<FAssetId> Dependencies{};

    /** A line about the selected asset */
    FString Info{};

    /** The asset that the references and the lines were found for */
    FAssetId ReferencesOf{};

    /** The change count they were found at; the largest value finds them again */
    uint64 ReferencesAt = UINT64_MAX;

    /** A second line about the selected asset, empty when it has nothing to add */
    FString InfoMore{};

    /** The warnings the second line's tooltip lists, one per line */
    FString InfoWarnings{};

    /** True while the selected asset is still being read, so the lines about it are made again each frame */
    bool bInfoPending = false;

    /** True while the selected asset's name is typed */
    bool bRenaming = false;

    /** The name being typed */
    FString Draft{};

    /** True while a delete waits for a yes */
    bool bConfirmingDelete = false;

    /** The folder typed in the Move… menu */
    FString MoveTarget{};

    /** The last command's message about the selected asset */
    FString Note{};

    /** True when the last command failed */
    bool bNoteFailed = false;

    /** The dialog that picks a file to import */
    MFileDialog ImportDialog{};

    /** The width of the folders, in pixels before scaling */
    float FoldersWidth = 170.0f;

    /** The width of the details, in pixels before scaling */
    float DetailsWidth = 270.0f;

    /** True for taller folder rows */
    bool bComfortableRows = false;

    /** How big the tiles are */
    EContentTileSize TileSize = EContentTileSize::Medium;
};
