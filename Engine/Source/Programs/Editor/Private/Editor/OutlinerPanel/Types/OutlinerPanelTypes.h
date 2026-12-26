#pragma once

#include "Authoring/SceneEditing/Types/FSceneKey.h"
#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"
#include "World/Types/FEntity.h"

// An entity of the Outliner's list
struct FOutlinerRow final
{
    /** The entity */
    FEntity Entity;

    /** Its parent, or an invalid handle */
    FEntity Parent;

    /** Its type for people: Prefab, Camera, Sprite or Entity */
    FStringView Type;

    /** The lowered name it is sorted under */
    FString SortName;

    /** True when it passes the search and the filters */
    bool bMatches = true;

    /** True when it or an entity under it passes the search and the filters */
    bool bNeeded = false;

    /** True when it differs from the saved scene */
    bool bUnsaved = false;

    /** Its first problem as a line, or empty */
    FString Problem;
};

// One line of the list, in the order the panel draws them: a folder or an entity, Depth steps in
struct FOutlinerLine final
{
    /** True for a folder's line, false for an entity's */
    bool bFolder = false;

    /** How many steps in the line is */
    int32 Depth = 0;

    /** The place of its entity in the list's rows, or of its folder in the list's folders */
    int32 Index = 0;

    /** True when the entity has children in the list, or the folder holds roots */
    bool bHasChildren = false;

    /** True when what it holds is folded */
    bool bFolded = false;
};

// What the Outliner's list was gathered from; the list is gathered again when any of it changes
struct FOutlinerKey final
{
    /** The document, whose world, unsaved objects and problems the list shows */
    FSceneKey Scene;

    /** True while the mouse was pressed in the panel, which keeps the rows in their order */
    bool bPressed = false;

    [[nodiscard]] bool operator==(const FOutlinerKey& Other) const = default;
};

// The Outliner's list, gathered from the shown world
struct FOutlinerList final
{
    /** Every entity but the scene's settings, sorted by label */
    TArray<FOutlinerRow> Rows;

    /** For each of Rows, its place in the order the world gave the entities in */
    TArray<int32> Order;

    /** The places in Rows of each entity's children, by the parent's number, in the order of Rows */
    TMap<uint32, TArray<int32>> Children;

    /** The folders of the roots, sorted; empty while folders are not shown or the list is filtered */
    TArray<FString> Folders;

    /** The lines to draw, in order: the one flat list that drawing, ranges and reveals all walk */
    TArray<FOutlinerLine> Lines;

    /** How many entities pass the search and the filters */
    int32 Shown = 0;

    /** How many entities are not saved */
    int32 Unsaved = 0;
};

// An entity's row as the panel draws it
struct FOutlinerEntityView final
{
    /** The entity */
    FEntity Entity;

    /** Its name */
    FString Name;

    /** Its type for people */
    FStringView Type;

    /** The icon of its type */
    FUIIcon Icon;

    /** The icon's color: the color of its main component, also while selected */
    FColor IconColor;

    /** The name's tone: quiet while hidden in the viewport */
    EUITone NameTone = EUITone::Normal;

    /** True when it is selected */
    bool bSelected = false;

    /** True when it differs from the saved scene */
    bool bUnsaved = false;

    /** True when it is hidden in the editor's viewport */
    bool bHidden = false;

    /** True when the viewport cannot pick it */
    bool bLocked = false;

    /** True when it has children in the list */
    bool bHasChildren = false;

    /** True when its children are folded */
    bool bFolded = false;

    /** True while it is renamed in place */
    bool bRenaming = false;

    /** The first problem of the entity, for people, or empty */
    FString Problem;

    /** The start of its id, or a dash */
    FString IdText;
};

// A folder's row as the panel draws it
struct FOutlinerFolderView final
{
    /** The folder's name */
    FString Folder;

    /** True when it is selected */
    bool bSelected = false;

    /** True when its content is folded */
    bool bFolded = false;
};

// The Outliner's own menu actions, as menu items carry them
enum class EOutlinerAction : uint8
{
    ToggleOnlyUnsaved,  // Show only the unsaved entities, or all
    ToggleOnlyProblems, // Show only the entities with problems, or all
    ToggleOnlyPrefabs,  // Show only the entities of prefab instances, or all
    ToggleType,         // Hide or show a type; Value: the type
    ToggleFolders,      // Group the roots by folder, or not
    ToggleTypes,        // Show the Type column, or hide it
    ToggleIds,          // Show the Id column, or hide it
    ToggleFolded,       // Fold a folder, or unfold it; Value: the folder
    FoldAll,            // Fold every entity and folder
    UnfoldAll,          // Unfold every entity and folder
    ClearFilters,       // Turn every filter off and clear the search
    TypeNewFolder,      // Keep the new folder's name; Value: the text typed
    MoveToNewFolder,    // Move the menu's entities into the new folder
    RenameFolder,       // Show a folder's name in Details; Value: the folder
};
