#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"

// A change that the property grid is about to make
struct FPropertyEdit final
{
    /** The property's path from the drawn struct, such as "Local.Location" */
    FString Path{};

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

    /** The world of the drawn object, for entity references, or null */
    class MWorld* World = nullptr;

    /** Only the properties whose names hold this text, or every one when empty */
    FStringView Search{};

    /** Only the properties that differ from their defaults */
    bool bChangedOnly = false;

    /** Told when a property's label is right-clicked, with the property's path from the drawn struct, such as "Local.Location"; may be null */
    TFunction<void(FStringView Path)> OnContextMenu{};

    /** The values a changed value differs from, such as a prefab's: an instance of the drawn struct. Null: the struct's defaults */
    const void* Base = nullptr;

    /** True for a property, by its path, whose value differs between the entities edited together; null while one entity is edited */
    TFunction<bool(FStringView Path)> IsMixed{};

    /** Told when the "Multiple Values" of a property is clicked, with its path, so its field shows from then on */
    TFunction<void(FStringView Path)> OnRevealMixed{};
};

// What a row of the property grid is
enum class EPropertyRow : uint8
{
    Category, // A category's header
    Struct,   // A struct's name; its properties follow, one level in
    Value,    // A property with its field
    ReadOnly, // A property that cannot change, behind a lock
    Mixed,    // A property whose value differs between the entities edited together
};

// One row of the property grid, as the library lays them out
struct FPropertyRowView final
{
    EPropertyRow Kind = EPropertyRow::Value;

    /** The label, indented by its depth, and its tooltip */
    FString Label{};
    FString Tooltip{};

    /** True when the value differs from its default, or from the prefab's */
    bool bChanged = false;

    /** The path from the drawn struct, such as "Local.Location", and an id for the row's widgets */
    FString Path{};
    FString Id{};

    /** The property, the struct it is in, the object of that struct, its value, and the base it compares with */
    const FPropertyInfo* Property = nullptr;
    const FStructInfo* Struct = nullptr;
    void* Object = nullptr;
    void* Value = nullptr;
    const void* Base = nullptr;

    /** For a struct: its type's name. For a read-only value: its text, and true when it is never saved */
    FString Text{};
    bool bTransient = false;

    /** The reset arrow's tooltip */
    FString ResetTooltip{};
};

// The label of a picker field (an enum, an asset or an entity), and the menu it opens
struct FPropertyPickerView final
{
    FString Label{};
    bool bMissing = false;
    FString Tooltip{};

    /** The menu's entries, and the one in use, or IndexNone */
    TArray<FString> Choices{};
    int32 Chosen = IndexNone;
};
