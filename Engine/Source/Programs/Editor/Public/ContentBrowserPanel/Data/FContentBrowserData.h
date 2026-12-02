#pragma once

#include "Commands/Library/FAssetCommands.h"
#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "Audio/MAudio.h"
#include "CoreMinimal.h"
#include "Platform/MFileDialog.h"
#include "UI/Data/FUIStyle.h"
#include "ContentBrowserPanel/ContentBrowserPanelTypes.h"

// The Content Browser's state: the one source of truth for the tool, which only its library reads and writes
struct FContentBrowserData final
{
    /** The shown folder in Content; empty for Content itself */
    FString Folder{};

    /** The kinds shown, or every kind when empty, and text that the names must contain */
    TArray<EAssetType> TypeFilters{};
    FString Search{};

    /** True while the row of filter chips shows; and the kinds that have a chip there */
    bool bShowFilters = false;
    TArray<EAssetType> FilterChips{};

    /** The selected asset */
    FAssetId Selected{};

    /** The textures shown as pictures and the sounds heard or described, kept while the panel exists, and the sound playing */
    TMap<FAssetId, TSharedPtr<class MTexture>> Pictures{};
    TMap<FAssetId, TSharedPtr<class MSound>> Sounds{};

    /** Each sound's waveform, found once */
    TMap<FAssetId, TArray<float>> Waveforms{};
    FSoundHandle Hearing{};

    /** What points at the selected asset, what it points at, and the line about it; the asset and the change count they were found at */
    TArray<FAssetReference> References{};
    TArray<FAssetId> Dependencies{};
    FString Info{};
    FAssetId ReferencesOf{};
    uint64 ReferencesAt = UINT64_MAX;

    /** True while the selected asset's name is typed, and the name being typed */
    bool bRenaming = false;
    FString Draft{};

    /** True while a delete waits for a yes */
    bool bConfirmingDelete = false;

    /** The folder typed in the Move… menu */
    FString MoveTarget{};

    /** The last command's message about the selected asset, and whether it failed */
    FString Note{};
    bool bNoteFailed = false;

    /** The dialog that picks a file to import */
    MFileDialog ImportDialog{};

    /** The widths of the folders and of the details, in pixels before scaling */
    float FoldersWidth = 170.0f;
    float DetailsWidth = 270.0f;

    /** True for taller folder rows, and how big the tiles are */
    bool bComfortableRows = false;
    EContentTileSize TileSize = EContentTileSize::Medium;
};
