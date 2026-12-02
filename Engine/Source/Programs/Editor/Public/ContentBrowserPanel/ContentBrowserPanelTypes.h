#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"

// How big the Content Browser's tiles are
enum class EContentTileSize : uint8
{
    Small,
    Medium,
    Large,
};

// A step of the breadcrumb: Content, then each folder down to the shown one
struct FContentCrumbView final
{
    FString Label{};
    FString Path{};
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
    FString Name{};
    int32 Count = 0;
    int32 Depth = 0;
    bool bSelected = false;
};

// An asset's tile
// One sprite of a prefab's picture on its tile
struct FContentPicturePart final
{
    /** The sprite's texture, as the UI draws it */
    uint64 PictureId = 0;

    /** Where it lies in the picture, from 0 to 1 across and down */
    FVector2 Min{};
    FVector2 Max{};

    /** The part of its texture it shows, from 0 to 1 */
    FVector2 UvMin{0.0f, 0.0f};
    FVector2 UvMax{1.0f, 1.0f};

    /** Its tint */
    FColor Tint = FColor::White();
};

// An asset's tile in the Content Browser
struct FContentTileView final
{
    /** The asset, its file's name, and its kind's name */
    FAssetId Id{};
    FString Name{};
    FString TypeName{};

    /** The kind's color, the tint behind its picture, and its icon when it has no picture */
    FColor Color{};
    FColor Background{};
    EUIIcon Icon = EUIIcon::File;

    /** True when it is the selected asset, and what its tooltip says */
    bool bSelected = false;
    FString Tooltip{};

    /** The picture: a texture's, or a flipbook's sheet; none for an asset that has none */
    uint64 PictureId = 0;

    /** The size of what the picture shows, in pixels: the texture, or a flipbook's frame */
    FVector2 PictureSize{};

    /** The part of the picture shown, from 0 to 1: all of it, or a flipbook's frame now */
    FVector2 PictureUvMin{0.0f, 0.0f};
    FVector2 PictureUvMax{1.0f, 1.0f};

    /** A sound's loudness along its length, each from 0 to 1 */
    TArray<float> Waveform{};

    /** A prefab's sprites, laid out as the prefab places them */
    TArray<FContentPicturePart> Parts{};
};

// What points at the selected asset
struct FContentReferenceView final
{
    FString Where{};
    FString Field{};
};

// What the selected asset points at
struct FContentDependencyView final
{
    FAssetId Id{};
    FString Path{};
};

// The selected asset's details
struct FContentDetailsView final
{
    /** False when no asset is selected */
    bool bHasAsset = false;
    FString TypeTag{};
    EUITone Tone = EUITone::Muted;
    FString Name{};
    FString Line{};
    FString Path{};
    FString ShortId{};
    FString FullId{};
    FString MetaFile{};
    FString Note{};
    bool bNoteFailed = false;
    bool bCanEdit = true;
    bool bRenaming = false;
    FString Draft{};
    bool bConfirmingDelete = false;
    FString DeleteTitle{};
    FString DeleteText{};
    bool bDeleteBreaks = false;
    FString DeleteButton{};
    TArray<FContentReferenceView> References{};
    FString ReferencesTitle{};
    TArray<FContentDependencyView> Dependencies{};
};

// A folder that Move… can move the selected asset to
struct FContentMoveChoiceView final
{
    FString Label{};
    FString Path{};
    bool bCurrent = false;
};

// The Content Browser's own menu actions
enum class EContentAction : uint8
{
    OpenScene,
    EditPrefab,
    PlaceInScene,
    PlaySound,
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
