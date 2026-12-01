#pragma once

#include "CoreMinimal.h"
#include "World/World.h"

// An entity of the Outliner's list
struct FOutlinerRow final
{
    /** The entity */
    FEntity Entity;

    /** Its parent, or an invalid handle */
    FEntity Parent;

    /** Its kind for people: Prefab, Camera, Sprite or Entity */
    FStringView Kind;

    /** True when it passes the search and the filters */
    bool bMatches = true;
};

// The Outliner's list, gathered again each frame from the shown world
struct FOutlinerList final
{
    /** Every entity but the scene's settings, sorted by label */
    TArray<FOutlinerRow> Rows;

    /** The folders of the roots, sorted; empty while folders are not shown */
    TArray<FString> Folders;

    /** How many entities pass the search and the filters, and how many are not saved */
    int32 Shown = 0;
    int32 Unsaved = 0;
};

// What the Outliner can be asked to show only
enum class EOutlinerOnly : uint8
{
    Unsaved,  // Entities with changes that are not saved
    Problems, // Entities with a problem
    Prefabs,  // The entities of prefab instances
};

// The Outliner's state: the one source of truth for the tool, which only its library reads and writes
struct FOutlinerData final
{
    /** The search */
    FString Search;

    /** Show only the unsaved entities, those with problems, those of prefab instances */
    bool bOnlyUnsaved = false;
    bool bOnlyProblems = false;
    bool bOnlyPrefabs = false;

    /** The kinds not shown */
    TArray<FString> HiddenKinds;

    /** Group the roots by folder, show the Id column, sort the labels from Z to A */
    bool bShowFolders = true;
    bool bShowIds = true;
    bool bDescending = false;

    /** The numbers of the folded entities, and the names of the folded folders */
    TArray<uint32> FoldedEntities;
    TArray<FString> FoldedFolders;

    /** The entities' rows in the order this frame draws them, and the order of the last frame, for a Shift click that selects a range */
    TArray<FEntity> DrawnRows;
    TArray<FEntity> LastDrawnRows;

    /** The entity being renamed in place, the name being typed, and whether the field takes the keyboard next */
    FEntity Renaming;
    FString RenameDraft;
    bool bRenameFocus = false;

    /** The new folder name typed in the Move to Folder menu */
    FString NewFolder;
};
