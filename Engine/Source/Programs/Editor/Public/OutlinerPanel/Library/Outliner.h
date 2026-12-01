#pragma once

#include "CoreMinimal.h"
#include "OutlinerPanel/Data/OutlinerData.h"

// The Outliner's library: everything that reads or changes the Outliner's state, as static
// functions that take it. The panel draws what these give and passes what the user did to them
//
// Owner of:   nothing; the state is FOutlinerData, which the caller keeps
// Writes:     the FOutlinerData passed in, and the editor's selection through Click and Select
// Reads:      the editor's shown world, scene and problems
// Events:     none
// Uses:       the editor, its commands
// Saved:      nothing
class FOutliner final
{
public: // Functions
    FOutliner() = delete;

    /** The shown world's entities as rows, sorted and filtered by Data, with the folders and the counts */
    [[nodiscard]] static FOutlinerList GatherList(const FOutlinerData& Data, class MEditor& Editor);

    /** True when the search or a filter is on: the list is then flat, without folders or trees */
    [[nodiscard]] static bool IsFiltered(const FOutlinerData& Data);

    /** True when Row or one of its children passes the search and the filters */
    [[nodiscard]] static bool IsNeeded(const FOutlinerRow& Row, const TArray<FOutlinerRow>& Rows);

    /** True when an entity of Rows has Entity as its parent */
    [[nodiscard]] static bool HasChildren(FEntity Entity, const TArray<FOutlinerRow>& Rows);

    /** How many roots of Rows are in Folder */
    [[nodiscard]] static int32 CountRootsIn(FStringView Folder, const TArray<FOutlinerRow>& Rows);

    /** How many rows of Rows are of Kind, such as "Prefab" */
    [[nodiscard]] static int32 CountKind(FStringView Kind, const TArray<FOutlinerRow>& Rows);

    /** The kind of Entity for people: Prefab for an instance's root, then Camera, Sprite or Entity */
    [[nodiscard]] static FStringView GetKind(FEntity Entity);

    // The search and the filters

    /** The search */
    [[nodiscard]] static const FString& GetSearch(const FOutlinerData& Data) { return Data.Search; }

    /** Sets the search */
    static void SetSearch(FOutlinerData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** True while Only is on */
    [[nodiscard]] static bool IsOnly(const FOutlinerData& Data, EOutlinerOnly Only);

    /** Switches Only on or off */
    static void ToggleOnly(FOutlinerData& Data, EOutlinerOnly Only);

    /** The kinds not shown */
    [[nodiscard]] static const TArray<FString>& GetHiddenKinds(const FOutlinerData& Data) { return Data.HiddenKinds; }

    /** Shows Kind again when it is hidden, or hides it */
    static void ToggleKind(FOutlinerData& Data, FStringView Kind);

    /** How many filters are on, the search not counted */
    [[nodiscard]] static int32 CountFilters(const FOutlinerData& Data);

    /** Takes every filter and the search away */
    static void ClearFilters(FOutlinerData& Data);

    // The view

    /** True while roots are grouped by folder */
    [[nodiscard]] static bool AreFoldersShown(const FOutlinerData& Data) { return Data.bShowFolders; }

    /** Groups roots by folder, or stops */
    static void ToggleFolders(FOutlinerData& Data) { Data.bShowFolders = !Data.bShowFolders; }

    /** True while the Id column shows */
    [[nodiscard]] static bool AreIdsShown(const FOutlinerData& Data) { return Data.bShowIds; }

    /** Shows the Id column, or hides it */
    static void ToggleIds(FOutlinerData& Data) { Data.bShowIds = !Data.bShowIds; }

    /** True while the labels sort from Z to A */
    [[nodiscard]] static bool IsDescending(const FOutlinerData& Data) { return Data.bDescending; }

    /** Turns the sort around */
    static void ToggleSort(FOutlinerData& Data) { Data.bDescending = !Data.bDescending; }

    /** True while Entity's children are folded away */
    [[nodiscard]] static bool IsFolded(const FOutlinerData& Data, FEntity Entity) { return Data.FoldedEntities.Contains(Entity.GetNumber()); }

    /** True while what Folder holds is folded away */
    [[nodiscard]] static bool IsFolded(const FOutlinerData& Data, FStringView Folder) { return Data.FoldedFolders.Contains(FString(Folder)); }

    /** Folds Entity's children, or unfolds them */
    static void ToggleFolded(FOutlinerData& Data, FEntity Entity);

    /** Folds what Folder holds, or unfolds it */
    static void ToggleFolded(FOutlinerData& Data, FStringView Folder);

    /** Unfolds every entity and folder */
    static void UnfoldAll(FOutlinerData& Data);

    // Rows and the selection

    /** Starts a frame of rows: the rows drawn last frame become the order a Shift click reads */
    static void BeginRows(FOutlinerData& Data);

    /** Notes that the row of Entity is drawn next, in this frame's order */
    static void AddRow(FOutlinerData& Data, FEntity Entity) { Data.DrawnRows.Add(Entity); }

    /** A click on Entity's row: alone; with Ctrl it joins or leaves the selection; with Shift, the rows from the primary one to it */
    static void Click(const FOutlinerData& Data, class MEditor& Editor, FEntity Entity, bool bCtrl, bool bShift);

    /** A right click on Entity's row: it is selected, unless it is part of the selection already, so a menu acts on all of it */
    static void RightClick(class MEditor& Editor, FEntity Entity);

    /** What the menu of Entity acts on: every selected entity when Entity is one of several selected, or Entity alone */
    [[nodiscard]] static TArray<FEntity> GetMenuTargets(class MEditor& Editor, FEntity Entity);

    /** The references of Entities, separated by commas, as commands take them */
    [[nodiscard]] static FString JoinReferences(TArrayView<const FEntity> Entities);

    // Renaming in place

    /** Starts renaming the selected entity */
    static void StartRename(FOutlinerData& Data, class MEditor& Editor);

    /** True while Entity is being renamed */
    [[nodiscard]] static bool IsRenaming(const FOutlinerData& Data, FEntity Entity) { return Entity.IsValid() && Data.Renaming == Entity; }

    /** The name being typed */
    [[nodiscard]] static const FString& GetRenameDraft(const FOutlinerData& Data) { return Data.RenameDraft; }

    /** Keeps the name being typed */
    static void SetRenameDraft(FOutlinerData& Data, FStringView Text) { Data.RenameDraft = FString(Text); }

    /** True once after a rename starts, so the field takes the keyboard */
    [[nodiscard]] static bool TakeRenameFocus(FOutlinerData& Data);

    /** Ends the rename: with bSubmitted, renames the entity through the command when the name changed */
    static void EndRename(FOutlinerData& Data, class MEditor& Editor, bool bSubmitted);

    // Moving to a new folder

    /** The new folder name typed in the Move to Folder menu */
    [[nodiscard]] static const FString& GetNewFolder(const FOutlinerData& Data) { return Data.NewFolder; }

    /** Keeps the new folder name being typed */
    static void SetNewFolder(FOutlinerData& Data, FStringView Text) { Data.NewFolder = FString(Text); }

    /** Moves Entities into the typed folder through the command; false when no name is typed */
    static bool MoveToNewFolder(FOutlinerData& Data, class MEditor& Editor, TArrayView<const FEntity> Entities);
};
