#pragma once

#include "CoreMinimal.h"
#include "UI/UITypes.h"
#include "UI/Data/FUIStyle.h"
#include "World/MWorld.h"
#include "OutlinerPanel/OutlinerPanelTypes.h"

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
