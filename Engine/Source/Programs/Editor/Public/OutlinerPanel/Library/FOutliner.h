#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "OutlinerPanel/Data/FOutlinerData.h"

// Everything the Outliner shows and does: it gathers and filters the world's entities, turns them
// into the lines the panel draws, builds the panel's menus as items, and runs what the user chose
class FOutliner final
{
public: // Functions
    FOutliner() = delete;

    /** The id of the Outliner panel */
    static constexpr FStringView PanelId = "Scene.Outliner";

    /** The id of the Scenes panel */
    static constexpr FStringView ScenesPanelId = "Scene.Scenes";

    /** Registers the Outliner's commands, such as outliner.rename (F2), which act on Data */
    static void RegisterCommands(FOutlinerData& Data, class MEditor& Editor);

    /** Removes the Outliner's commands */
    static void UnregisterCommands(class MEditor& Editor);

    // The list

    /**
     * Gathers the list of this frame into Data. When the selection changed since the last frame, other than by a click
     * on the Outliner's rows, it first unfolds the way to the primary entity, and asks for the line of that entity, or
     * of the selected folder, to be scrolled into view
     */
    static void Refresh(FOutlinerData& Data, class MEditor& Editor);

    /**
     * Takes the selection change Serial: true once for a change the list has not seen, and then, when the list shows
     * a tree, unfolds the way to Primary
     */
    static bool Follow(FOutlinerData& Data, uint64 Serial, MEntity Primary);

    /** True when the list shows a tree: no search and no filter flatten it */
    [[nodiscard]] static bool IsTree(const FOutlinerData& Data) { return !HasFilters(Data) && Data.Search.IsEmpty(); }

    /** The shown world's entities as rows, sorted and filtered by Data, with the folders, the lines and the counts */
    [[nodiscard]] static FOutlinerList GatherList(const FOutlinerData& Data, class MEditor& Editor);

    /**
     * Fills the lines of List, in order: a flat list while filtered, otherwise folders with their roots, then the
     * other roots, each with its children unless folded
     */
    static void BuildLines(const FOutlinerData& Data, FOutlinerList& List);

    /** Unfolds Entity's parents and, while folders show, the folder of its root, so its line shows */
    static void UnfoldTo(FOutlinerData& Data, MEntity Entity);

    /** The place of Entity's line in List's lines, or IndexNone when it has none */
    [[nodiscard]] static int32 FindLine(const FOutlinerList& List, MEntity Entity);

    /** The place of Primary's line, or of Folder's line when Primary is not valid, or IndexNone */
    [[nodiscard]] static int32 FindSelectionLine(const FOutlinerList& List, MEntity Primary, FStringView Folder);

    /** The entities whose lines lie from From's to To's, folders skipped, To last: To alone when either has no line */
    [[nodiscard]] static TArray<MEntity> GetRange(const FOutlinerList& List, MEntity From, MEntity To);

    /** True once when Line is the line to scroll into view */
    [[nodiscard]] static bool TakeReveal(FOutlinerData& Data, int32 Line);

    /** How the panel draws the entity's line Line of the list in Data */
    [[nodiscard]] static FOutlinerEntityView DescribeEntity(const FOutlinerData& Data, class MEditor& Editor, const FOutlinerLine& Line);

    /** How the panel draws the folder's line Line of the list in Data */
    [[nodiscard]] static FOutlinerFolderView DescribeFolder(const FOutlinerData& Data, class MEditor& Editor, const FOutlinerLine& Line);

    /** The kind of Entity for people: Prefab for an instance's root, then Camera, Sprite or Entity */
    [[nodiscard]] static FStringView GetKind(MEntity Entity);

    /** What the panel says when there is nothing to list, or empty when the list has rows that show */
    [[nodiscard]] static FString GetEmptyMessage(class MEditor& Editor, const FOutlinerList& List);

    /** True when the list has entities but none passes the search and the filters */
    [[nodiscard]] static bool IsNothingShown(const FOutlinerList& List) { return !List.Rows.IsEmpty() && List.Shown == 0; }

    /** The foot's two texts */
    [[nodiscard]] static FOutlinerFootView DescribeFoot(class MEditor& Editor, const FOutlinerList& List);

    // The bar

    /** How many filters are on, shown on the Filter button */
    [[nodiscard]] static int32 CountFilters(const FOutlinerData& Data);

    /** True when a filter is on, so the Filter button stands out */
    [[nodiscard]] static bool HasFilters(const FOutlinerData& Data) { return CountFilters(Data) > 0; }

    /** Turns every filter off and clears the search */
    static void ClearFilters(FOutlinerData& Data);

    /** The tag of the world the list shows when it is not the scene's edit world, such as Play world, or empty */
    [[nodiscard]] static FStringView GetWorldTag(class MEditor& Editor);

    /** The tone of the world's tag */
    [[nodiscard]] static EUITone GetWorldTagTone(class MEditor& Editor);

    /** The chips of the filters that are on, each an action that takes its filter off, then Clear All */
    [[nodiscard]] static TArray<FMenuItem> GetChips(const FOutlinerData& Data);

    /** The search */
    [[nodiscard]] static const FString& GetSearch(const FOutlinerData& Data) { return Data.Search; }

    /** Sets the search */
    static void SetSearch(FOutlinerData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** The Label column's header, with the way the sort goes */
    [[nodiscard]] static FStringView GetLabelHeader(const FOutlinerData& Data);

    /** True while the Type column shows */
    [[nodiscard]] static bool AreTypesShown(const FOutlinerData& Data) { return Data.bShowTypes; }

    /** True while the Id column shows */
    [[nodiscard]] static bool AreIdsShown(const FOutlinerData& Data) { return Data.bShowIds; }

    /** Adds an entity in the middle of the view */
    static void AddEntity(class MEditor& Editor);

    // What the user does to rows

    /** A click on Entity's row: alone; with Ctrl it joins or leaves the selection; with Shift, the rows from the primary one to it */
    static void Click(FOutlinerData& Data, class MEditor& Editor, MEntity Entity, bool bCtrl, bool bShift);

    /** A right click on Entity's row: it is selected, unless it is part of the selection already, so its menu acts on all of it */
    static void RightClick(FOutlinerData& Data, class MEditor& Editor, MEntity Entity);

    /** A click, or a right click, on Folder's row: the folder is selected */
    static void ClickFolder(FOutlinerData& Data, class MEditor& Editor, FStringView Folder);

    /** Hides Entity in the editor's viewport, or shows it again */
    static void ToggleHidden(class MEditor& Editor, MEntity Entity);

    /** Folds Entity's children, or unfolds them */
    static void ToggleFolded(FOutlinerData& Data, MEntity Entity);

    /** Folds Folder's content, or unfolds it */
    static void ToggleFolded(FOutlinerData& Data, FStringView Folder);

    // Menus

    /** The Filter menu */
    [[nodiscard]] static TArray<FMenuItem> BuildFilterMenu(const FOutlinerData& Data, class MEditor& Editor, const FOutlinerList& List);

    /** The ⋯ menu: the columns to show, and folding everything while the list is a tree */
    [[nodiscard]] static TArray<FMenuItem> BuildMoreMenu(const FOutlinerData& Data);

    /** The menu of Entity's row, which acts on every selected entity when Entity is one of several selected */
    [[nodiscard]] static TArray<FMenuItem> BuildEntityMenu(FOutlinerData& Data, class MEditor& Editor, MEntity Entity);

    /** The menu of Folder's row */
    [[nodiscard]] static TArray<FMenuItem> BuildFolderMenu(const FOutlinerData& Data, class MEditor& Editor, FStringView Folder);

    /** The menu of the empty space */
    [[nodiscard]] static TArray<FMenuItem> BuildEmptyMenu(class MEditor& Editor);

    /** Runs what was chosen in a menu, or among the chips: an Outliner action or a command */
    [[nodiscard]] static FRunResult RunMenuItem(
        FOutlinerData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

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

    /** Starts a new scene, asking first when work would be lost */
    static void NewScene(class MEditor& Editor);

    /** Asks for a new name and saves the open scene under it */
    static void SaveSceneAs(class MEditor& Editor);
};
