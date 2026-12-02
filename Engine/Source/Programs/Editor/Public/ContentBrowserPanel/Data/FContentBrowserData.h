#pragma once

#include "Commands/Library/FAssetCommands.h"
#include "Assets/FAssetId.h"
#include "Assets/Library/FAssetTypes.h"
#include "Audio/MAudio.h"
#include "CoreMinimal.h"
#include "Platform/MFileDialog.h"
#include "UI/Data/FUIStyle.h"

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
    FString Label{};
    TOptional<EAssetType> Type{};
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
struct FContentTileView final
{
    FAssetId Id{};
    FString Name{};
    FString TypeName{};
    EUITone Tone = EUITone::Muted;
    bool bSelected = false;
    FString Tooltip{};

    /** The texture's picture, or none for an asset that is not a texture or cannot load */
    uint64 PictureId = 0;
    FVector2 PictureSize{};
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
};

// The Content Browser's state: the one source of truth for the tool, which only its library reads and writes
struct FContentBrowserData final
{
    /** The shown folder in Content; empty for Content itself */
    FString Folder{};

    /** The kind shown, or every kind when empty, and text that the names must contain */
    TOptional<EAssetType> TypeFilter{};
    FString Search{};

    /** The selected asset */
    FAssetId Selected{};

    /** The textures shown as pictures and the sounds heard or described, kept while the panel exists, and the sound playing */
    TMap<FAssetId, TSharedPtr<class MTexture>> Pictures{};
    TMap<FAssetId, TSharedPtr<class MSound>> Sounds{};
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
