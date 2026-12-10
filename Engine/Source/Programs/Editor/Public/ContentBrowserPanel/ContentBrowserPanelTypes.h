#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"
#include "UI/UITypes.h"

// How big the Content Browser's tiles are
enum class EContentTileSize : uint8
{
    Small,
    Medium,
    Large,
};

// A place the Content Browser showed: Back and Forward return to it
struct FContentPlace final
{
    /** The shown folder in Content; empty for Content itself */
    FString Folder{};

    /** The asset selected there */
    FAssetId Selected{};

    [[nodiscard]] bool operator==(const FContentPlace& Other) const = default;
};

// A step of the breadcrumb: Content, then each folder down to the shown one
struct FContentCrumbView final
{
    /** The folder's name, or "Content" */
    FString Label{};

    /** The folder's path in Content */
    FString Path{};

    /** True for the shown folder */
    bool bCurrent = false;
};

// A chip that shows only one kind of asset, or every kind
struct FContentTypeChipView final
{
    /** The kind's name for people, such as "Sound" */
    FString Label{};

    /** The kind it filters by */
    EAssetType Type = EAssetType::Texture;

    /** The kind's color */
    FColor Color{};

    /** True while it filters */
    bool bOn = false;
};

// A folder of Content, as the tree shows it
struct FContentFolderView final
{
    /** Its path in Content, such as "Sprites/Ships"; empty for Content itself */
    FString Path{};

    /** Its own name, the last part of its path */
    FString Name{};

    /** How many assets are in it and under it */
    int32 Count = 0;

    /** How many folders it is under, for its indent */
    int32 Depth = 0;

    /** True for the shown folder */
    bool bSelected = false;
};

// An asset's tile in the Content Browser
struct FContentTileView final
{
    /** The asset */
    FAssetId Id{};

    /** Its file's name */
    FString Name{};

    /** Its kind's name */
    FString TypeName{};

    /** The picture of what it is */
    FAssetThumbnailView Thumbnail{};

    /** True when it is the selected asset */
    bool bSelected = false;

    /** Its file and what a double click does */
    FString Tooltip{};
};

// What points at the selected asset
struct FContentReferenceView final
{
    /** The file or entity that points at it */
    FString Where{};

    /** The field that holds its id */
    FString Field{};
};

// What the selected asset points at
struct FContentDependencyView final
{
    /** The asset pointed at */
    FAssetId Id{};

    /** Its path in Content */
    FString Path{};
};

// The selected asset's details
struct FContentDetailsView final
{
    /** False when no asset is selected */
    bool bHasAsset = false;

    /** Its kind's name in capitals */
    FString TypeTag{};

    /** Its kind's tone */
    EUITone Tone = EUITone::Muted;

    /** Its name without the extension */
    FString Name{};

    /** Its kind and a line about it */
    FString Line{};

    /** A second line, empty when there is none */
    FString MoreLine{};

    /** The second line's tooltip */
    FString MoreTooltip{};

    /** Its path in Content */
    FString Path{};

    /** The start of its id */
    FString ShortId{};

    /** Its whole id */
    FString FullId{};

    /** The name of the file that keeps its id */
    FString MetaFile{};

    /** The last command's message about it */
    FString Note{};

    /** True when the last command failed */
    bool bNoteFailed = false;

    /** False while the game plays */
    bool bCanEdit = true;

    /** True while its new name is typed */
    bool bRenaming = false;

    /** The name being typed */
    FString Draft{};

    /** True while a delete waits for a yes */
    bool bConfirmingDelete = false;

    /** The delete question's title */
    FString DeleteTitle{};

    /** What the delete does */
    FString DeleteText{};

    /** True when something points at it, so the delete breaks references */
    bool bDeleteBreaks = false;

    /** The delete button's label */
    FString DeleteButton{};

    /** What points at it */
    TArray<FContentReferenceView> References{};

    /** The title over what points at it, with their count */
    FString ReferencesTitle{};

    /** What it points at */
    TArray<FContentDependencyView> Dependencies{};
};

// A folder that Move… can move the selected asset to
struct FContentMoveChoiceView final
{
    /** The folder's path, starting at Content */
    FString Label{};

    /** The folder's path in Content */
    FString Path{};

    /** True for the folder the asset is in */
    bool bCurrent = false;
};

// The Content Browser's own menu actions
enum class EContentAction : uint8
{
    OpenScene,
    EditPrefab,
    PlaceInScene,
    PlaySound,
    ViewAsset,
    OpenInApp,
    ShowInFolder,
    Rename,
    Duplicate,
    ShowReferences,
    CopyId,
    Delete,
    RowsCompact,
    RowsComfortable,
    TilesSmall,
    TilesMedium,
    TilesLarge,
    ToggleFilters,
    ToggleFilterChip, // Value: the kind's name, as .meta files write it
    ClearFilters,
};
