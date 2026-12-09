#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "World/MEntity.h"

// An entity of the Outliner's list
struct FOutlinerRow final
{
    /** The entity */
    MEntity Entity{};

    /** Its parent, or an invalid handle */
    MEntity Parent{};

    /** Its kind for people: Prefab, Camera, Sprite or Entity */
    FStringView Kind{};

    /** True when it passes the search and the filters */
    bool bMatches = true;

    /** True when it or an entity under it passes the search and the filters */
    bool bNeeded = false;

    /** True when it differs from the saved scene */
    bool bUnsaved = false;

    /** Its first problem as a line, or empty */
    FString Problem{};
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

    /** How many roots a folder's line holds */
    int32 Count = 0;

    /** True when the entity has children in the list, or the folder holds roots */
    bool bHasChildren = false;

    /** True when what it holds is folded */
    bool bFolded = false;
};

// The Outliner's list, gathered again each frame from the shown world
struct FOutlinerList final
{
    /** Every entity but the scene's settings, sorted by label */
    TArray<FOutlinerRow> Rows{};

    /** The places in Rows of each entity's children, by the parent's number, in the order of Rows */
    TMap<uint32, TArray<int32>> Children{};

    /** The folders of the roots, sorted; empty while folders are not shown or the list is filtered */
    TArray<FString> Folders{};

    /** The lines to draw, in order: the one flat list that drawing, ranges and reveals all walk */
    TArray<FOutlinerLine> Lines{};

    /** How many entities pass the search and the filters */
    int32 Shown = 0;

    /** How many entities are not saved */
    int32 Unsaved = 0;
};

// An entity's row as the panel draws it
struct FOutlinerEntityView final
{
    /** The entity */
    MEntity Entity{};

    /** Its name */
    FString Name{};

    /** Its kind for people */
    FStringView Kind{};

    /** The icon of its kind */
    EUIIcon Icon{};

    /** The icon's tone: accent when selected, prefab for an instance's entity */
    EUITone IconTone = EUITone::Faint;

    /** The name's tone: faint while hidden in the viewport */
    EUITone NameTone = EUITone::Normal;

    /** True when it is selected */
    bool bSelected = false;

    /** True when it differs from the saved scene */
    bool bUnsaved = false;

    /** True when it is hidden in the editor's viewport */
    bool bHidden = false;

    /** True when it has children in the list */
    bool bHasChildren = false;

    /** True when its children are folded */
    bool bFolded = false;

    /** True while it is renamed in place */
    bool bRenaming = false;

    /** The first problem of the entity, for people, or empty */
    FString Problem{};

    /** The start of its id, or a dash */
    FString IdText{};
};

// The foot of the panel: what shows and is unsaved, and what is selected
struct FOutlinerFootView final
{
    /** The counts of what shows and what is unsaved */
    FString Left{};

    /** How many entities are selected */
    FString Right{};
};

// A folder's row as the panel draws it
struct FOutlinerFolderView final
{
    /** The folder's name */
    FString Folder{};

    /** How many roots it holds */
    int32 Count = 0;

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
    ToggleKind,         // Hide or show a kind; Value: the kind
    ToggleFolders,      // Group the roots by folder, or not
    ToggleTypes,        // Show the Type column, or hide it
    ToggleIds,          // Show the Id column, or hide it
    ToggleSort,         // Sort the other way
    ToggleFolded,       // Fold a folder, or unfold it; Value: the folder
    FoldAll,            // Fold every entity and folder
    UnfoldAll,          // Unfold every entity and folder
    ClearFilters,       // Turn every filter off and clear the search
    TypeNewFolder,      // Keep the new folder's name; Value: the text typed
    MoveToNewFolder,    // Move the menu's entities into the new folder
    RenameFolder,       // Show a folder's name in Details; Value: the folder
};

// A scene of the project, as the Scenes panel lists it
struct FOutlinerScene final
{
    /** The scene's reference */
    FString Reference{};

    /** True for the open scene */
    bool bOpen = false;
};
