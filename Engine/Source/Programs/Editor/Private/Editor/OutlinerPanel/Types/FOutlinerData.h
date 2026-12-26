#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlinerPanel/Types/OutlinerPanelTypes.h"
#include "World/Types/FEntity.h"

// The Outliner's state
struct FOutlinerData final
{
    /** The search */
    FString Search;

    /** Show only the entities with unsaved changes */
    bool bOnlyUnsaved = false;

    /** Show only the entities with a problem */
    bool bOnlyProblems = false;

    /** Show only the entities of prefab instances */
    bool bOnlyPrefabs = false;

    /** The types not shown */
    TArray<FString> HiddenTypes;

    /** Group the roots by folder */
    bool bShowFolders = true;

    /** Show the Type column */
    bool bShowTypes = false;

    /** Show the Id column */
    bool bShowIds = false;

    /** The numbers of the folded entities */
    TSet<uint32> FoldedEntities;

    /** The numbers of the prefab instances opened to show their parts; the others show as one line */
    TSet<uint32> OpenPrefabs;

    /** The names of the folded folders */
    TArray<FString> FoldedFolders;

    /** The list: its rows, and the lines in the order they are drawn */
    FOutlinerList List;

    /** What the list was gathered from. Whatever changes the search, the filters or the folds above unsets it */
    TOptional<FOutlinerKey> ListKey;

    /** The selection change that the list followed last */
    uint64 SeenSelection = 0;

    /** Where a Shift-click's range starts: the row last clicked without Shift */
    FEntity Anchor;

    /** The line to scroll into view when it is drawn in this frame, or IndexNone */
    int32 RevealLine = IndexNone;

    /** The entity being renamed in place */
    FEntity Renaming;


    /** True when the rename field takes the keyboard next */
    bool bRenameFocus = false;

    /** The entities a menu's Move to New Folder acts on */
    TArray<FEntity> MoveTargets;

    /** The new folder name typed */
    FString NewFolder;
};
