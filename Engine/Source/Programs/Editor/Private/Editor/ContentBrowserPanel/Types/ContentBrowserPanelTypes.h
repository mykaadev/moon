#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Types/UITypes.h"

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

    /** The search typed there */
    FString Search;

    /** The types shown there, or every type when empty */
    TArray<FName> TypeFilters;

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

// What the tiles were made for: they are made again when one of these changes
struct FContentTilesKey final
{
    /** The registry's scan count */
    uint64 ScanCount = UINT64_MAX;

    /** The shown folder */
    FString Folder;

    /** The search */
    FString Search;

    /** The types shown */
    TArray<FName> TypeFilters;

    [[nodiscard]] bool operator==(const FContentTilesKey& Other) const = default;
};

// A tile in the Content Browser: an asset, or a folder to go into
struct FContentTileView final
{
    /** The asset; not valid for a folder */
    FAssetId Id;

    /** The folder's path, such as Content/Sprites; empty for an asset */
    FString Folder;

    /** Its name, without the extension */
    FString Name;

    /** The line under the name: an asset's type, or where it is while the tiles show a search */
    FString Detail;

    /** True when Detail is a place, not a type */
    bool bShowsPlace = false;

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

    /** The asset to show when it is clicked; not valid when there is none */
    FAssetId Holder;

    /** For a file that may point at it, why it cannot be read; else empty */
    FString Reason;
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

// The details of what is selected: one asset, several, or a folder
struct FContentDetailsView final
{
    /** False when nothing is selected */
    bool bHasSelection = false;

    /** True for one asset, which has a place, dependencies and settings of its own */
    bool bOneAsset = false;

    /** True when it can have a new name: one asset or a folder */
    bool bCanRename = false;

    /** Its type's name in capitals, or how many are selected */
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

    /** False while the game plays */
    bool bCanEdit = true;

    /** Why the asset cannot change, and what to do instead; empty for the project's */
    FString KeptText;

    /** True while a delete waits for a yes */
    bool bConfirmingDelete = false;

    /** The delete question's title */
    FString DeleteTitle;

    /** What the delete does */
    FString DeleteText;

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
    EditTogether,
    PlaceInScene,
    ShowInFileManager,
    Rename,
    Duplicate,
    Copy,
    Cut,
    Paste,
    CopyPath,
    Delete,
    NewFolder,
    NewAsset, // Value: the type's name
    Import,
    Replace,
    SelectAll,
    Undo,
    Redo,
    TilesSmall,
    TilesMedium,
    TilesLarge,
    ToggleType, // Value: the type's name, as asset files write it
    ClearFilters,
};

// Keys that act in the Content Browser while it has the keyboard, and in the scene elsewhere
struct FContentKeyView final
{
    /** Keys that do InAction */
    FContentKeyView(EContentAction InAction, FString InKeys)
        : Action(InAction)
        , Keys(MoveTemp(InKeys))
    {
    }

    /** What the keys do */
    EContentAction Action = EContentAction::Open;

    /** The keys, such as "Ctrl D", the ones that the user gave the same action in the scene */
    FString Keys;
};
