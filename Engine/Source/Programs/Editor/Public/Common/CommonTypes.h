#pragma once

#include "CoreMinimal.h"
#include "Reflection/ReflectionTypes.h"
#include "UI/UITypes.h"

// One sprite of a prefab's picture
struct FAssetPicturePart final
{
    /** The sprite's texture, as the UI draws it */
    uint64 PictureId = 0;

    /** Its top-left corner in the picture, from 0 to 1 across and down */
    FVector2 Min{};

    /** Its bottom-right corner in the picture, from 0 to 1 across and down */
    FVector2 Max{};

    /** The top-left corner of the part of its texture it shows, from 0 to 1 */
    FVector2 UvMin{0.0f, 0.0f};

    /** The bottom-right corner of the part of its texture it shows, from 0 to 1 */
    FVector2 UvMax{1.0f, 1.0f};

    /** Its tint */
    FColor Tint = FColor::White();
};

// A picture of what an asset is, as a tile or a picker draws it
struct FAssetThumbnailView final
{
    /** The kind's color */
    FColor Color{};

    /** The tint behind the picture */
    FColor Background{};

    /** The kind's icon, shown when there is no picture */
    EUIIcon Icon = EUIIcon::File;

    /** The picture: a texture's, or a flipbook's sheet; none for an asset that has none */
    uint64 PictureId = 0;

    /** The size of what the picture shows, in pixels: the texture, or a flipbook's frame */
    FVector2 PictureSize{};

    /** The top-left corner of the part of the picture shown, from 0 to 1: all of it, or a flipbook's frame now */
    FVector2 PictureUvMin{0.0f, 0.0f};

    /** The bottom-right corner of the part of the picture shown, from 0 to 1 */
    FVector2 PictureUvMax{1.0f, 1.0f};

    /** A sound's loudness along its length, each from 0 to 1 */
    TArray<float> Waveform{};

    /** A prefab's sprites, laid out as the prefab places them */
    TArray<FAssetPicturePart> Parts{};
};

// What an entry of a menu is
enum class EMenuItemKind : uint8
{
    Command,      // Runs CommandId with Arguments
    Lines,        // Runs each of Lines as one undo step titled Label
    Action,       // Something of the tool that built the menu, by Action and Value; its library runs it
    Unavailable,  // Shows Label greyed out, with the reason as its tooltip
    Header,       // A faint line saying what the menu is about, with a separator under it
    Section,      // A section's label
    Separator,    // A line between groups
    SubmenuBegin, // Opens a submenu named Label; the items up to its SubmenuEnd are in it
    SubmenuEnd,   // Ends the submenu
    Field,        // A text field with Value, and Label as its hint; typing changes it, as an Action with the new text
    Note,         // A small faint line of text
};

// What a menu list reports: the chosen item, and for a field the text typed
struct FMenuChoice final
{
    /** The index of the chosen or typed-in item, or IndexNone */
    int32 Index = IndexNone;

    /** For a field: the text it holds now */
    FString Value{};

    /** True when an item was chosen or typed in */
    [[nodiscard]] bool IsSet() const { return Index != IndexNone; }
};

// What running an editor action gave, for a notice; an empty message shows nothing
struct FRunResult final
{
    /** The notice's text */
    FString Message{};

    /** The notice's kind: Warning when the action failed */
    EUINotify Kind = EUINotify::Info;
};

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

    /** The picture of an asset and its kind's name, for the pickers' menus; may be empty */
    TFunction<FAssetThumbnailView(const struct FAssetEntry& Entry)> DescribeAsset{};

    /** The world of the drawn object, for entity references, or null */
    class MWorld* World = nullptr;

    /** The registered types, to offer only the entities that have the behavior a reference needs; null offers every entity */
    const class MComponentRegistry* Types = nullptr;

    /** The part names of a mesh, for a string that names one of its parts; unset while the mesh is being read. Null offers no parts */
    TFunction<TOptional<TArray<FString>>(const struct FAssetId& Mesh)> GetMeshParts{};

    /** Only the properties whose names hold this text, or every one when empty */
    FStringView Search{};

    /** A property of the drawn struct, by its name, that the grid leaves out; empty for none */
    FStringView HiddenProperty{};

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
    EPropertyRow Kind = EPropertyRow::Value;

    /** The label, indented by its depth */
    FString Label{};

    /** The label's tooltip */
    FString Tooltip{};

    /** True when the value differs from its default, or from the prefab's */
    bool bChanged = false;

    /** The path from the drawn struct, such as "Local.Location" */
    FString Path{};

    /** An id for the row's widgets */
    FString Id{};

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
    FString Text{};

    /** For a read-only value: true when it is never saved */
    bool bTransient = false;

    /** The reset arrow's tooltip */
    FString ResetTooltip{};

    /** For an element of a list, its index in the list; IndexNone otherwise */
    int32 ElementIndex = IndexNone;

    /** For an element of a list, the list's description; null otherwise */
    const struct FListInfo* List = nullptr;

    /** For an element of a list, the list itself; null otherwise */
    void* ListValue = nullptr;

    /** For an element of a list, the list's path, such as "Meshes" */
    FString ListPath{};
};

// The label of a picker field (an enum, an asset or an entity), and the menu it opens
struct FPropertyPickerView final
{
    /** What the field says */
    FString Label{};

    /** True when the value points at nothing that exists, shown in pink */
    bool bMissing = false;

    /** The field's tooltip */
    FString Tooltip{};

    /** The menu's entries */
    TArray<FString> Choices{};

    /** The entry in use, or IndexNone */
    int32 Chosen = IndexNone;

    /** For assets, when the grid can picture them: a picture for each entry; empty otherwise */
    TArray<FAssetThumbnailView> Thumbnails{};

    /** For assets, when the grid can picture them: the kind's name for each entry; empty otherwise */
    TArray<FString> Notes{};

    /** For assets, when the grid can picture them: each entry's path, such as "Content/Meshes/Crate"; empty
     *  otherwise */
    TArray<FString> Paths{};

    /** For an asset, the picture of the one in use */
    TOptional<FAssetThumbnailView> Current{};
};
