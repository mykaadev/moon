#pragma once

#include "CoreMinimal.h"
#include "OutlinerPanel/OutlinerPanelTypes.h"
#include "World/MEntity.h"

// The Outliner's state
struct FOutlinerData final
{
    /** The search */
    FString Search{};

    /** Show only the entities with unsaved changes */
    bool bOnlyUnsaved = false;

    /** Show only the entities with a problem */
    bool bOnlyProblems = false;

    /** Show only the entities of prefab instances */
    bool bOnlyPrefabs = false;

    /** The kinds not shown */
    TArray<FString> HiddenKinds{};

    /** Group the roots by folder */
    bool bShowFolders = true;

    /** Show the Id column */
    bool bShowIds = true;

    /** Sort the labels from Z to A */
    bool bDescending = false;

    /** The numbers of the folded entities */
    TArray<uint32> FoldedEntities{};

    /** The names of the folded folders */
    TArray<FString> FoldedFolders{};

    /** The entities' rows in the order they are drawn this frame, for a Shift click that selects a range */
    TArray<MEntity> RowOrder{};

    /** The entity being renamed in place */
    MEntity Renaming{};

    /** The name being typed */
    FString RenameDraft{};

    /** True when the rename field takes the keyboard next */
    bool bRenameFocus = false;

    /** The entities a menu's Move to New Folder acts on */
    TArray<MEntity> MoveTargets{};

    /** The new folder name typed */
    FString NewFolder{};
};
