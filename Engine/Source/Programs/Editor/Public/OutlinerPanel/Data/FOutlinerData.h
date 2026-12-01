#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "UI/Data/FUIStyle.h"
#include "World/MWorld.h"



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
};

// The Outliner's list, gathered again each frame from the shown world
struct FOutlinerList final
{
    /** Every entity but the scene's settings, sorted by label */
    TArray<FOutlinerRow> Rows{};

    /** The folders of the roots, sorted; empty while folders are not shown or the list is filtered */
    TArray<FString> Folders{};

    /** How many entities pass the search and the filters, and how many are not saved */
    int32 Shown = 0;
    int32 Unsaved = 0;
};

// An entity's row as the panel draws it
struct FOutlinerEntityView final
{
    MEntity Entity{};
    FString Name{};
    FStringView Kind{};
    EUIIcon Icon{};
    EUITone IconTone = EUITone::Faint;
    EUITone NameTone = EUITone::Normal;
    bool bSelected = false;
    bool bUnsaved = false;
    bool bHidden = false;
    bool bHasChildren = false;
    bool bFolded = false;
    bool bRenaming = false;

    /** The first problem of the entity, for people, or empty */
    FString Problem{};

    /** The start of its id, or a dash */
    FString IdText{};
};

// A folder's row as the panel draws it
struct FOutlinerFolderView final
{
    FString Folder{};
    int32 Count = 0;
    bool bSelected = false;
    bool bFolded = false;
};

// One line of the list, in the order the panel draws them: a folder or an entity, Depth steps in
struct FOutlinerLine final
{
    bool bFolder = false;
    int32 Depth = 0;
    FOutlinerFolderView Folder{};
    FOutlinerEntityView Entity{};
};

// What the Outliner can be asked to show only
enum class EOutlinerOnly : uint8
{
    Unsaved,  // Entities with changes that are not saved
    Problems, // Entities with a problem
    Prefabs,  // The entities of prefab instances
};

// The Outliner's own menu actions, as menu items carry them
enum class EOutlinerAction : uint8
{
    ToggleOnlyUnsaved,
    ToggleOnlyProblems,
    ToggleOnlyPrefabs,
    ToggleKind,     // Value: the kind
    ToggleFolders,
    ToggleIds,
    ToggleSort,
    ToggleFolded,   // Value: the folder
    UnfoldAll,
    ClearFilters,
    TypeNewFolder,  // Value: the text typed
    MoveToNewFolder,
    RenameFolder,   // Value: the folder
};

// A scene of the project, as the Scenes panel lists it
struct FOutlinerScene final
{
    FString Reference{};
    bool bOpen = false;
};

// The Outliner's state: the one source of truth for the tool, which only its library reads and writes
struct FOutlinerData final
{
    /** The search */
    FString Search{};

    /** Show only the unsaved entities, those with problems, those of prefab instances */
    bool bOnlyUnsaved = false;
    bool bOnlyProblems = false;
    bool bOnlyPrefabs = false;

    /** The kinds not shown */
    TArray<FString> HiddenKinds{};

    /** Group the roots by folder, show the Id column, sort the labels from Z to A */
    bool bShowFolders = true;
    bool bShowIds = true;
    bool bDescending = false;

    /** The numbers of the folded entities, and the names of the folded folders */
    TArray<uint32> FoldedEntities{};
    TArray<FString> FoldedFolders{};

    /** The entities' rows in the order they are drawn this frame, for a Shift click that selects a range */
    TArray<MEntity> RowOrder{};

    /** The entity being renamed in place, the name being typed, and whether the field takes the keyboard next */
    MEntity Renaming{};
    FString RenameDraft{};
    bool bRenameFocus = false;

    /** The entities a menu's Move to New Folder acts on, and the new folder name typed */
    TArray<MEntity> MoveTargets{};
    FString NewFolder{};
};
