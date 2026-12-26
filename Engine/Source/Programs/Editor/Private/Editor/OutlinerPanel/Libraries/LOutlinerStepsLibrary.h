#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"

// The steps that the Outliner's source files share
class LOutlinerStepsLibrary final
{
public: // Functions
    LOutlinerStepsLibrary() = delete;

    // The list

    /** Sorts each row under the name it had in Last, so that no row moves under the mouse */
    static void KeepSortNames(FOutlinerList& List, const FOutlinerList& Last);

    /** Sorts the rows of List A to Z by their lowered names, then by entity number; at once when the order of Last is still right */
    static void SortRows(FOutlinerList& List, const FOutlinerList& Last);

    /** The first problem of each entity that has one, as a line, by the entity's number */
    [[nodiscard]] static TMap<uint32, FString> GetProblems(class MEditor& Editor);

    /** Marks each row of List unsaved, with its problem and match, and counts what shows */
    static void MarkRows(const FOutlinerData& Data, class MEditor& Editor, FOutlinerList& List);

    /** True when Row passes the search and the filters of Data */
    [[nodiscard]] static bool Matches(const FOutlinerData& Data, const FOutlinerRow& Row);

    /** Fills the children of each row of List, and marks the rows needed to reach a match */
    static void LinkRows(FOutlinerList& List);

    /** The folders of the roots of List, sorted */
    [[nodiscard]] static TArray<FString> GetRootFolders(const FOutlinerList& List);

    /** The places in List of the roots in each folder, by folder */
    [[nodiscard]] static TMap<FString, TArray<int32>> GetFolderRoots(const FOutlinerList& List);

    /** How many rows of List are of Type */
    [[nodiscard]] static int32 CountType(const FOutlinerList& List, FStringView Type);

    // The lines

    /** Folds every entity with children and every folder of the list in Data */
    static void FoldAll(FOutlinerData& Data);

    /** True for the root of a placed prefab, which shows as one line until it is opened */
    [[nodiscard]] static bool IsInstanceRoot(FEntity Entity);

    /** True when Entity's line hides the lines under it */
    [[nodiscard]] static bool IsFolded(const FOutlinerData& Data, FEntity Entity);

    /** Folds or unfolds Entity's line */
    static void SetFolded(FOutlinerData& Data, FEntity Entity, bool bFolded);

    /** Adds to List the line of row Index, Depth steps in, then its children's unless folded */
    static void AddLine(const FOutlinerData& Data, FOutlinerList& List, int32 Index, int32 Depth, bool bTree);

    // The menus

    /** The references of Entities, joined by commas, as commands take them */
    [[nodiscard]] static FString JoinReferences(TArrayView<const FEntity> Entities);

    /** The folders that the shown world's entities are in, sorted */
    [[nodiscard]] static TArray<FString> GetWorldFolders(class MEditor& Editor);

    /** Adds the Move to Folder submenu, which moves Targets, for the menu of Entity */
    static void AddMoveToFolderItems(TArray<FMenuItem>& Items, const FOutlinerData& Data, class MEditor& Editor,
        FEntity Entity, FStringView Targets);

    /** Moves the entities of the last entity menu into the folder typed, then clears it */
    static void MoveToNewFolder(FOutlinerData& Data, class MEditor& Editor);
};
