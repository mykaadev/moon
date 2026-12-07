#pragma once

#include "CoreMinimal.h"
#include "OutlinerPanel/Library/FOutliner.h"

class MEditor;

// The steps that the Outliner's source files share
class FOutlinerSteps final
{
public: // Functions
    FOutlinerSteps() = delete;

    // The list

    /** Sorts the rows of List by their lowered names in SortNames, then by entity number, A to Z or Z to A */
    static void SortRows(FOutlinerList& List, const TArray<FString>& SortNames, bool bDescending);

    /** The first problem of each entity that has one, as a line, by the entity's number */
    [[nodiscard]] static TMap<uint32, FString> GetProblems(MEditor& Editor);

    /** Marks each row of List unsaved, with its problem and whether it matches, and counts what shows and is unsaved */
    static void MarkRows(const FOutlinerData& Data, MEditor& Editor, FOutlinerList& List);

    /** True when Row passes the search and the filters of Data */
    [[nodiscard]] static bool Matches(const FOutlinerData& Data, const FOutlinerRow& Row);

    /** Fills the children of each row of List, and marks the rows needed to reach a match */
    static void LinkRows(FOutlinerList& List);

    /** The folders of the roots of List, sorted */
    [[nodiscard]] static TArray<FString> GetRootFolders(const FOutlinerList& List);

    /** The places in List of the roots in each folder, by folder */
    [[nodiscard]] static TMap<FString, TArray<int32>> GetFolderRoots(const FOutlinerList& List);

    /** How many rows of List are of Kind */
    [[nodiscard]] static int32 CountKind(const FOutlinerList& List, FStringView Kind);

    // The lines

    /** Adds the line of Row, Depth steps in, then its children's unless folded; bTree false for a flat list */
    static void AddLine(TArray<FOutlinerLine>& Lines, FOutlinerData& Data, MEditor& Editor, const FOutlinerRow& Row, const FOutlinerList& List, int32 Depth, bool bTree);

    /** How the panel draws Row */
    [[nodiscard]] static FOutlinerEntityView DescribeEntity(const FOutlinerData& Data, MEditor& Editor, const FOutlinerRow& Row, bool bHasChildren);

    // The menus

    /** The references of Entities, joined by commas, as commands take them */
    [[nodiscard]] static FString JoinReferences(TArrayView<const MEntity> Entities);

    /** The folders that the shown world's entities are in, sorted */
    [[nodiscard]] static TArray<FString> GetWorldFolders(MEditor& Editor);

    /** Adds the Create Child submenu for the entity Reference */
    static void AddCreateChildItems(TArray<FMenuItem>& Items, MEditor& Editor, FStringView Reference);

    /** Adds the Move to Folder submenu, which moves Targets, for the menu of Entity */
    static void AddMoveToFolderItems(TArray<FMenuItem>& Items, const FOutlinerData& Data, MEditor& Editor, MEntity Entity, FStringView Targets);

    /** Adds the Prefab submenu: the actions of Entity's instance, or making one */
    static void AddPrefabItems(TArray<FMenuItem>& Items, MEditor& Editor, MEntity Entity, FStringView Reference);

    /** Moves the entities of the last entity menu into the folder typed, then clears it */
    static void MoveToNewFolder(FOutlinerData& Data, MEditor& Editor);

    /** Turns every filter off and clears the search */
    static void ClearFilters(FOutlinerData& Data);
};
