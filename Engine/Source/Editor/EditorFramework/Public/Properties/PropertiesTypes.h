#pragma once

#include "CoreMinimal.h"
#include "Reflection/ReflectionTypes.h"
#include "Thumbnails/ThumbnailsTypes.h"
#include "UI/UITypes.h"

// A change that the property grid is about to make
//
//     OnBeforeEdit(FPropertyEdit("Local.Location"));
struct FPropertyEdit final
{
    /** A change without a property yet */
    FPropertyEdit() = default;

    /** A change of the property at InPath, or its reset when bInReset */
    explicit FPropertyEdit(FStringView InPath, bool bInReset = false)
        : Path(InPath)
        , bReset(bInReset)
    {
    }

    /** The property's path from the drawn struct, such as "Local.Location" */
    FString Path;

    /** True when the property goes back to its default */
    bool bReset = false;
};

// Called before the grid writes a value, while the value from before is still there
using FPropertyEditFunction = TFunction<void(const FPropertyEdit& Edit)>;

// What the grid needs to name values that point elsewhere, and which properties it shows
struct FPropertyGridContext final
{
    /** The project's assets, for asset ids, or null */
    const class MAssetRegistry* Assets = nullptr;

    /** The picture of an asset and its type's name, for the pickers' menus; may be empty */
    TFunction<FAssetThumbnailView(const struct FAssetEntry& Entry)> DescribeAsset{};

    /** The world of the drawn object, for entity references, or null */
    class MWorld* World = nullptr;

    /** The registered types, to offer only the entities that have the behavior a reference needs; null offers every entity */
    const class MComponentRegistry* Types = nullptr;

    /** The part names of a mesh, for a string that names one of its parts; unset while the mesh is being read. Null offers no parts */
    TFunction<TOptional<TArray<FString>>(const struct FAssetId& Mesh)> GetMeshParts{};

    /** Only the properties whose names hold this text, or every one when empty */
    FStringView Search;

    /** A property of the drawn struct, by its name, that the grid leaves out; empty for none */
    FStringView HiddenProperty;

    /**
     * Told when a property's label is right-clicked, with the property's path from the drawn struct, such as
     * "Local.Location"; may be null
     */
    TFunction<void(FStringView Path)> OnContextMenu{};

    /** The values a changed value differs from, such as a prefab's: an instance of the drawn struct. Null: the struct's defaults */
    const void* Base = nullptr;

    /** True for a property, by its path, whose value differs between the entities edited together; null while one entity is edited */
    TFunction<bool(FStringView Path)> IsMixed{};

    /** Told when the "Multiple Values" of a property is clicked, with its path, so its field shows from then on */
    TFunction<void(FStringView Path)> OnRevealMixed{};

    /** Told when Browse to Asset beside an asset field is clicked, with the field's asset; null leaves the button out */
    TFunction<void(const struct FAssetId& Asset)> OnBrowseAsset{};
};

// What a row of the property grid is
enum class EPropertyRow : uint8
{
    Category, // A category's header
    Struct,   // A struct's name; its properties follow, one level in
    Value,    // A property with its field
    ReadOnly, // A property that cannot change, behind a lock
    Mixed,    // A property whose value differs between the entities edited together
    List,     // A list's name, its count and a button that adds an element; its elements follow, one level in
};

// One row of the property grid
struct FPropertyRowView final
{
    /** What the row is */
    EPropertyRow Type = EPropertyRow::Value;

    /** The label, indented by its depth */
    FString Label;

    /** The label's tooltip */
    FString Tooltip;

    /** True when the value differs from its default, or from the prefab's */
    bool bChanged = false;

    /** The path from the drawn struct, such as "Local.Location" */
    FString Path;

    /** An id for the row's widgets */
    FString Id;

    /** The property */
    const struct FPropertyInfo* Property = nullptr;

    /** The struct the property is in */
    const struct FStructInfo* Struct = nullptr;

    /** The object of that struct */
    void* Object = nullptr;

    /** The property's value in the object */
    void* Value = nullptr;

    /** The object the value compares with, such as a prefab's; null for the defaults */
    const void* Base = nullptr;

    /** For a struct: its type's name. For a read-only value: its text */
    FString Text;

    /** For a read-only value: true when it is never saved */
    bool bTransient = false;

    /** The reset arrow's tooltip */
    FString ResetTooltip;

    /** For an element of a list, its index in the list; IndexNone otherwise */
    int32 ElementIndex = IndexNone;

    /** For an element of a list, the list's description; null otherwise */
    const struct FListInfo* List = nullptr;

    /** For an element of a list, the list itself; null otherwise */
    void* ListValue = nullptr;

    /** For an element of a list, the list's path, such as "Meshes" */
    FString ListPath;
};

// The label of a picker field (an enum, an asset or an entity), and the menu it opens
struct FPropertyPickerView final
{
    /** What the field says */
    FString Label;

    /** True when the value points at nothing that exists, shown in pink */
    bool bMissing = false;

    /** The field's tooltip */
    FString Tooltip;

    /** The menu's entries */
    TArray<FString> Choices;

    /** The entry in use, or IndexNone */
    int32 Chosen = IndexNone;

    /** For assets, when the grid can picture them: a picture for each entry; empty otherwise */
    TArray<FAssetThumbnailView> Thumbnails;

    /** For assets, when the grid can picture them: the type's name for each entry; empty otherwise */
    TArray<FString> Notes;

    /** For assets, when the grid can picture them: each entry's path, such as "Content/Meshes/Crate"; empty
     *  otherwise */
    TArray<FString> Paths;

    /** For an asset, the picture of the one in use */
    TOptional<FAssetThumbnailView> Current;
};
