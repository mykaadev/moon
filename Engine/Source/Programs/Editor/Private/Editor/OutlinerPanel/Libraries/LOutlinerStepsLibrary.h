#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"

// The steps that the Outliner's source files share
class LOutlinerStepsLibrary final
{
public: // Functions
    LOutlinerStepsLibrary() = delete;

    // The list

    /** Brings the rows in Data up to date with World, sorted A to Z. Only the rows of what changed are made again, and while
        bPressed they stay at their place, so that no row moves under the mouse. True when any changed */
    static bool UpdateRows(FOutlinerData& Data, class MWorld& World, bool bPressed);

    /** The entities whose rows have to be made again: all of World when the list showed another world */
    [[nodiscard]] static TArray<FEntity> TakeChanged(FOutlinerData& Data, class MWorld& World);

    /** True when Entity has a row: a scene's settings show in Details with nothing selected, and generated entities nowhere */
    [[nodiscard]] static bool IsListed(FEntity Entity);

    /** True when the row Left comes before the row Right: by their lowered names, then by their entities' numbers */
    [[nodiscard]] static bool IsBefore(const FOutlinerRow& Left, const FOutlinerRow& Right);

    /** The first problem of each entity that has one, as a line, by the entity's number */
    [[nodiscard]] static TMap<uint32, FString> GetProblems(class MEditor& Editor);

    /** Marks each row of List unsaved, with its problem and match, and counts what shows */
    static void MarkRows(const FOutlinerData& Data, class MEditor& Editor, FOutlinerList& List);

    /** True when Row passes the search and the filters of Data */
    [[nodiscard]] static bool Matches(const FOutlinerData& Data, class MEditor& Editor, const FOutlinerRow& Row);

    /** Links each row of List to its children, and marks the rows needed to reach a match */
    static void LinkRows(FOutlinerList& List);

    /** The folders of the roots of List, sorted */
    [[nodiscard]] static TArray<FString> GetRootFolders(const FOutlinerList& List);

    /** The places in List of the roots in each folder, by folder */
    [[nodiscard]] static TMap<FString, TArray<int32>> GetFolderRoots(const FOutlinerList& List);

    /** How many entities with a row the shown world has of each type */
    [[nodiscard]] static TMap<FString, int32> CountTypes(class MEditor& Editor);

    /** How many entities with a row are not saved */
    [[nodiscard]] static int32 CountUnsaved(class MEditor& Editor);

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
