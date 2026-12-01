#pragma once

#include "Common/Data/MenuItem.h"
#include "Common/Library/Menus.h"
#include "CoreMinimal.h"
#include "OutlinerPanel/Data/OutlinerData.h"

// The Outliner's library: everything the Outliner shows and does, as static functions over its
// state. It gathers and filters the world's entities, turns them into the lines the panel draws,
// builds the panel's menus as items, and runs what the user chose
//
// Owner of:   nothing; the state is FOutlinerData, which the caller keeps
// Writes:     the FOutlinerData passed in; the editor's selection and hidden entities; the edit world through commands
// Reads:      the editor's shown world, scene, problems and selection
// Events:     none
// Uses:       the editor, its commands, FMenus
// Saved:      nothing
class FOutliner final
{
public: // Types
    /** The foot of the panel: what shows and is unsaved, and what is selected */
    struct FFoot
    {
        FString Left;
        FString Right;
    };

public: // Functions
    FOutliner() = delete;

    /** Registers the Outliner's commands, such as outliner.rename (F2), which act on Data */
    static void RegisterCommands(FOutlinerData& Data, class MEditor& Editor);

    /** Removes them */
    static void UnregisterCommands(class MEditor& Editor);

    // The list

    /** The shown world's entities as rows, sorted and filtered by Data, with the folders and the counts */
    [[nodiscard]] static FOutlinerList GatherList(const FOutlinerData& Data, class MEditor& Editor);

    /** The lines to draw, in order: a flat list while filtered, otherwise folders with their roots, then the other roots, each with its children unless folded. Keeps the entities' order for Shift clicks */
    [[nodiscard]] static TArray<FOutlinerLine> BuildLines(FOutlinerData& Data, class MEditor& Editor, const FOutlinerList& List);

    /** The kind of Entity for people: Prefab for an instance's root, then Camera, Sprite or Entity */
    [[nodiscard]] static FStringView GetKind(FEntity Entity);

    /** What the panel says when there is nothing to list, or empty when the list has rows that show */
    [[nodiscard]] static FString GetEmptyMessage(class MEditor& Editor, const FOutlinerList& List);

    /** True when the list has entities but none passes the search and the filters */
    [[nodiscard]] static bool IsNothingShown(const FOutlinerList& List) { return !List.Rows.IsEmpty() && List.Shown == 0; }

    /** The foot's two texts */
    [[nodiscard]] static FFoot DescribeFoot(class MEditor& Editor, const FOutlinerList& List);

    // The bar

    /** The Filter button's label, with how many filters are on */
    [[nodiscard]] static FString GetFilterLabel(const FOutlinerData& Data);

    /** True when a filter is on, so the Filter button stands out */
    [[nodiscard]] static bool HasFilters(const FOutlinerData& Data);

    /** The world the list shows, as its tag says it, and the tag's tone */
    [[nodiscard]] static FStringView GetWorldTag(class MEditor& Editor);
    [[nodiscard]] static EUITone GetWorldTagTone(class MEditor& Editor);

    /** The chips of the filters that are on, each an action that takes its filter off, then Clear All */
    [[nodiscard]] static TArray<FMenuItem> GetChips(const FOutlinerData& Data);

    /** The search */
    [[nodiscard]] static const FString& GetSearch(const FOutlinerData& Data) { return Data.Search; }

    /** Sets the search */
    static void SetSearch(FOutlinerData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** The Label column's header, with the way the sort goes */
    [[nodiscard]] static FStringView GetLabelHeader(const FOutlinerData& Data);

    /** True while the Id column shows */
    [[nodiscard]] static bool AreIdsShown(const FOutlinerData& Data) { return Data.bShowIds; }

    /** Adds an entity in the middle of the view */
    static void AddEntity(class MEditor& Editor);

    // What the user does to rows

    /** A click on Entity's row: alone; with Ctrl it joins or leaves the selection; with Shift, the rows from the primary one to it */
    static void Click(const FOutlinerData& Data, class MEditor& Editor, FEntity Entity, bool bCtrl, bool bShift);

    /** A right click on Entity's row: it is selected, unless it is part of the selection already, so its menu acts on all of it */
    static void RightClick(class MEditor& Editor, FEntity Entity);

    /** A click, or a right click, on Folder's row: the folder is selected */
    static void ClickFolder(class MEditor& Editor, FStringView Folder);

    /** Hides Entity in the editor's viewport, or shows it again */
    static void ToggleHidden(class MEditor& Editor, FEntity Entity);

    /** Folds Entity's children, or Folder's content, or unfolds them */
    static void ToggleFolded(FOutlinerData& Data, FEntity Entity);
    static void ToggleFolded(FOutlinerData& Data, FStringView Folder);

    // Menus

    /** The Filter menu */
    [[nodiscard]] static TArray<FMenuItem> BuildFilterMenu(const FOutlinerData& Data, class MEditor& Editor, const FOutlinerList& List);

    /** The menu of Entity's row, which acts on every selected entity when Entity is one of several selected */
    [[nodiscard]] static TArray<FMenuItem> BuildEntityMenu(FOutlinerData& Data, class MEditor& Editor, FEntity Entity);

    /** The menu of Folder's row */
    [[nodiscard]] static TArray<FMenuItem> BuildFolderMenu(const FOutlinerData& Data, class MEditor& Editor, FStringView Folder);

    /** The menu of the empty space */
    [[nodiscard]] static TArray<FMenuItem> BuildEmptyMenu(const FOutlinerData& Data, class MEditor& Editor);

    /** Runs what was chosen in a menu, or among the chips: the Outliner's own actions here, commands through FMenus */
    [[nodiscard]] static FMenus::FRunResult RunMenuItem(FOutlinerData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

    // Renaming in place

    /** Starts renaming the selected entity */
    static void StartRename(FOutlinerData& Data, class MEditor& Editor);

    /** True when the rename can start: an entity is selected and the game does not play */
    [[nodiscard]] static bool CanRename(class MEditor& Editor);

    /** The name being typed */
    [[nodiscard]] static const FString& GetRenameDraft(const FOutlinerData& Data) { return Data.RenameDraft; }

    /** Keeps the name being typed */
    static void SetRenameDraft(FOutlinerData& Data, FStringView Text) { Data.RenameDraft = FString(Text); }

    /** True once after a rename starts, so the field takes the keyboard */
    [[nodiscard]] static bool TakeRenameFocus(FOutlinerData& Data);

    /** Ends the rename: with bSubmitted, renames the entity through the command when the name changed */
    static void EndRename(FOutlinerData& Data, class MEditor& Editor, bool bSubmitted);

    // The Scenes panel

    /** The project's scenes, the open one marked */
    [[nodiscard]] static TArray<FOutlinerScene> GetScenes(class MEditor& Editor);

    /** The line over the scenes, such as "2 scenes in Content/Scenes" */
    [[nodiscard]] static FString DescribeScenes(TArrayView<const FOutlinerScene> Scenes);

    /** A note when the open scene is not saved yet, or empty */
    [[nodiscard]] static FStringView GetScenesNote(class MEditor& Editor);

    /** True while scenes can be opened and made: the game does not play */
    [[nodiscard]] static bool CanChangeScene(class MEditor& Editor);

    /** Opens the scene Reference, asking first when work would be lost */
    static void OpenScene(class MEditor& Editor, FStringView Reference);

    /** Starts a new scene, or saves the open one under a new name, through the scene dialogs */
    static void NewScene(class MEditor& Editor);
    static void SaveSceneAs(class MEditor& Editor);
};
