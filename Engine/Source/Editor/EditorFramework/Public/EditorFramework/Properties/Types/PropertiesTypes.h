#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/ReflectionTypes.h"
#include "EditorFramework/Thumbnails/Types/ThumbnailsTypes.h"
#include "UI/Types/UITypes.h"
#include "World/Types/FEntityId.h"

// A change the property grid is about to make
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

    /** Which number of a value of several numbers Enter set, so that others take it also when it stays the same here, or IndexNone */
    int32 EnteredNumber = IndexNone;
};

// A value that the grid changes in one of several objects edited together, on its way to the others
struct FPropertyChange final
{
    /** The property's path, such as "Local.Location" */
    FString Path;

    /** The numbers a value of several numbers had before; empty when the whole value goes */
    TArray<float> Before;

    /** True when the property went back to its default */
    bool bReset = false;

    /** The number that goes to the others also when it is the same as before, or IndexNone */
    int32 EnteredNumber = IndexNone;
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

    /** The registered types, used to offer only fitting entities; null offers all */
    const class MComponentRegistry* Types = nullptr;

    /** The part names of a mesh; unset while the mesh is being read; null offers no parts */
    TFunction<TOptional<TArray<FString>>(const struct FAssetId& Mesh)> GetMeshParts{};

    /** The structs that have a field of their own; null for none */
    const class MPropertyFieldRegistry* Fields = nullptr;

    /** The texts that the text field Row picks from; unset for a field to type in; may be null */
    TFunction<TOptional<TArray<FString>>(const struct FPropertyRowView& Row)> GetChoices{};

    /** Only the properties whose names hold this text, or every one when empty */
    FStringView Search;

    /** Properties of the drawn struct, by their names, left out with all in them */
    TArray<FStringView> HiddenProperties;

    /** True to leave out what is as Base has it, or as the defaults do without a Base */
    bool bChangedOnly = false;

    /** The ids of the More rows that are open; null shows the advanced properties with the others */
    const TSet<FString>* OpenedRows = nullptr;

    /** Called when a property label is right-clicked, with its path; may be null */
    TFunction<void(FStringView Path)> OnContextMenu{};

    /** The values a changed value differs from, such as a prefab's */
    const void* Base = nullptr;

    /** True for a property path whose value differs among the entities edited */
    TFunction<bool(FStringView Path)> IsMixed{};

    /** Told when "Multiple Values" is clicked, with its path */
    TFunction<void(FStringView Path)> OnRevealMixed{};

    /** True for a property path whose field shows after that click while the value still differs; may be null */
    TFunction<bool(FStringView Path)> IsRevealedMixed{};

    /** What the drawn object is a part of, such as the graph around a node, with its struct; null for the drawn object itself */
    const struct FStructInfo* WholeStruct = nullptr;
    void* Whole = nullptr;

    /** True in a narrow place such as a node: a number has no slider, a choice no icon, and a property has its short name */
    bool bCompact = false;

    /** What a text or a choice shows while it is empty; for a value drawn alone */
    FStringView Hint;

    /** Called when Show in Content Browser is clicked, with the field's asset; null leaves the button out */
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
    AnyOf,    // A value of any type of a kind, with a field that picks the type; its properties follow, one level in
    More,     // A button that shows or hides the advanced properties of the struct above it
};

// One row of the property grid
struct FPropertyRowView final
{
    /** What the row is */
    EPropertyRow Type = EPropertyRow::Value;

    /** The label */
    FString Label;

    /** How deep in structs and lists the row is; 0 at the top */
    int32 Depth = 0;

    /** The label's tooltip */
    FString Tooltip;

    /** True when the value differs from its default, or from the prefab's; a struct leaves it to the rows under it */
    bool bChanged = false;

    /** True when others edited together with it hold another value, so that setting the one it shows is a change too */
    bool bOthersDiffer = false;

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

    /** What all of it is a part of, such as the graph around a node, with its struct */
    const struct FStructInfo* WholeStruct = nullptr;
    void* Whole = nullptr;

    /** The object the value compares with, such as a prefab's; null for the defaults */
    const void* Base = nullptr;

    /** For a struct: its type's name. For a read-only value: its text. For a value of any type: what is in it */
    FString Text;

    /** For a list and a value of any type: true when rows follow it, which it can fold */
    bool bFolds = false;

    /** For a More row: true while it shows the advanced properties */
    bool bOpened = false;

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

// One object of a table of objects
struct FPropertyTableRow final
{
    /** The object's name, with its icon */
    FString Name;
    FUIIcon Icon = EUIIcon::Box;
    FColor Color = FColor::White();

    /** The object, and the description of its type */
    const struct FStructInfo* Struct = nullptr;
    void* Object = nullptr;

    /** True for the chosen row */
    bool bSelected = false;

    /** True when the values only show */
    bool bReadOnly = false;

    /** The name while a person types another one, which a field then shows; null for any other row */
    FString* NewName = nullptr;

    /** True in the frame in which that field takes the keyboard */
    bool bFocusName = false;

    /** Whether the switch before the name is on; unset for a table without switches */
    TOptional<bool> bOn;
};

// A column of a table of objects: one property
struct FPropertyColumnView final
{
    /** The property's path, such as "Spawn.MinDepth" */
    FString Path;

    /** The property's name for people */
    FString Label;

    /** The width that its field needs, in UI pixels */
    float Width = 0.0f;
};

// What happened in a table of objects, each as the row's index or IndexNone
struct FPropertyTableEvent final
{
    /** The row with a value that changed */
    int32 Changed = IndexNone;

    /** The row that was clicked */
    int32 Picked = IndexNone;

    /** The row that was double-clicked */
    int32 Opened = IndexNone;

    /** The row that was right-clicked */
    int32 Menu = IndexNone;

    /** The row whose switch was clicked */
    int32 Toggled = IndexNone;

    /** The row whose new name is done */
    int32 Named = IndexNone;
};

// What the row of an asset in a picker's menu shows beside its name
struct FPropertyPickerAsset final
{
    /** Its picture */
    FAssetThumbnailView Thumbnail;

    /** Its type's name */
    FString Note;

    /** Its path; empty for the None entry */
    FString Path;
};

// The label of a picker field (an enum, an asset or an entity), and the menu it opens
struct FPropertyPickerView final
{
    /** What the field says */
    FString Label;

    /** True when the value points at nothing that exists, shown in pink */
    bool bMissing = false;

    /** True when the label only says what belongs there, shown fainter */
    bool bFaint = false;

    /** The field's tooltip */
    FString Tooltip;

    /** The menu's entries; none when only the closed field is described */
    TArray<FString> Choices;

    /** The entry in use, or IndexNone */
    int32 Chosen = IndexNone;

    /** What the menu's search says while it is empty; a short menu has no search */
    FString SearchHint;

    /** For assets, when the grid can picture them: describes the entry of Asset, which may load its file, so only an entry in view asks; null otherwise */
    TFunction<FPropertyPickerAsset(const FAssetId& Asset)> DescribeAsset{};

    /** For a picker without DescribeAsset that has its pictures already: one for each entry; empty otherwise */
    TArray<FAssetThumbnailView> Thumbnails;

    /** With Thumbnails, the type's name for each entry */
    TArray<FString> Notes;

    /** With Thumbnails, each entry's path */
    TArray<FString> Paths;

    /** For types: the group of each entry, whose name stands over its first one; empty otherwise */
    TArray<FString> Groups;

    /** For types: what each entry says when the mouse rests on it; empty otherwise */
    TArray<FString> Tooltips;

    /** For an asset, the picture of the one in use */
    TOptional<FAssetThumbnailView> Current;

    /** For assets, each entry's asset; none for the None entry */
    TArray<FAssetId> Assets;

    /** For entities, each entry's entity; none for the None entry */
    TArray<FEntityId> Entities;
};
