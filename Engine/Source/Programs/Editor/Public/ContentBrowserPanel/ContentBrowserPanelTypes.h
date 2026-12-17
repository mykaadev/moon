#pragma once

#include "CoreMinimal.h"
#include "Properties/PropertiesTypes.h"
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
    /** The folder Content, with nothing selected */
    FContentPlace() = default;

    /** The folder InFolder with the asset InSelected */
    FContentPlace(FString InFolder, FAssetId InSelected)
        : Folder(MoveTemp(InFolder))
        , Selected(InSelected)
    {
    }

    /** The shown folder, such as Content/Sprites */
    FString Folder = FString("Content");

    /** The asset selected there */
    FAssetId Selected;

    [[nodiscard]] bool operator==(const FContentPlace& Other) const = default;
};

// A step of the breadcrumb: Content or a module, then each folder down to the shown one
struct FContentCrumbView final
{
    /** The folder's name */
    FString Label;

    /** The folder's path, such as Content/Sprites */
    FString Path;

    /** True for the shown folder */
    bool bCurrent = false;
};

// A folder of Content or of a module, as the tree shows it
struct FContentFolderView final
{
    /** Its path, such as Content/Sprites/Ships or Blockout/Shapes */
    FString Path;

    /** Its own name, the last part of its path */
    FString Name;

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
    FAssetId Id;

    /** Its name, without the extension */
    FString Name;

    /** Its type's name */
    FString TypeName;

    /** The picture of what it is */
    FAssetThumbnailView Thumbnail;

    /** True when it is the selected asset */
    bool bSelected = false;

    /** Its name, type and file in Content, and what a double click does */
    FString Tooltip;
};

// What points at the selected asset
struct FContentReferenceView final
{
    /** The file or entity that points at it */
    FString Where;

    /** The field that holds its id */
    FString Field;
};

// What the selected asset points at
struct FContentDependencyView final
{
    /** The asset pointed at */
    FAssetId Id;

    /** Its name, without the extension */
    FString Name;

    /** Its file in Content, such as Content/Meshes/Crate.glb */
    FString Path;
};

// The selected asset's details
struct FContentDetailsView final
{
    /** False when no asset is selected */
    bool bHasAsset = false;

    /** Its type's name in capitals */
    FString TypeTag;

    /** Its type's tone */
    EUITone Tone = EUITone::Muted;

    /** Its name without the extension */
    FString Name;

    /** Its type and a line about it */
    FString Line;

    /** A second line, empty when there is none */
    FString MoreLine;

    /** The second line's tooltip */
    FString MoreTooltip;

    /** Its path in Content */
    FString Path;

    /** The last command's message about it */
    FString Note;

    /** True when the last command failed */
    bool bNoteFailed = false;

    /** False while the game plays */
    bool bCanEdit = true;

    /** Why the asset cannot change, and what to do instead, when it is a module's; empty for the project's */
    FString KeptText;

    /** True while its new name is typed */
    bool bRenaming = false;

    /** The name being typed */
    FString Draft;

    /** True while a delete waits for a yes */
    bool bConfirmingDelete = false;

    /** The delete question's title */
    FString DeleteTitle;

    /** What the delete does */
    FString DeleteText;

    /** True when something points at it, so the delete breaks references */
    bool bDeleteBreaks = false;

    /** The delete button's label */
    FString DeleteButton;

    /** What points at it */
    TArray<FContentReferenceView> References;

    /** The title over what points at it, with their count */
    FString ReferencesTitle;

    /** What it points at */
    TArray<FContentDependencyView> Dependencies;
};

// A folder that Move… can move the selected asset to
struct FContentMoveChoiceView final
{
    /** The folder's path, starting at Content */
    FString Path;

    /** True for the folder the asset is in */
    bool bCurrent = false;
};

// The Content Browser's own menu actions
enum class EContentAction : uint8
{
    Open,
    PlaceInScene,
    ShowInFileManager,
    Rename,
    Duplicate,
    ShowReferences,
    Delete,
    TilesSmall,
    TilesMedium,
    TilesLarge,
    ToggleType, // Value: the type's name, as .meta files write it
    ClearFilters,
};

// Keys that act on the selected asset while the Content Browser has the keyboard, and on the selected entity elsewhere
struct FContentKeyView final
{
    /** What the keys do to the asset */
    EContentAction Action = EContentAction::Open;

    /** The keys, such as "Ctrl D", the ones that the user gave the same action on entities */
    FString Keys;
};
