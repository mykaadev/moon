#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlinerPanel/Types/FOutlinerData.h"
#include "Editor/SceneDialogs/Types/SceneDialogsTypes.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// Everything the Outliner shows and does: gathers, filters, builds lines and menus
class LOutlinerLibrary final
{
public: // Functions
    LOutlinerLibrary() = delete;

    /** Registers the Outliner's commands, such as outliner.rename (F2), through Tool; they act on Data */
    static void RegisterCommands(class MEditorTool& Tool, FOutlinerData& Data, class MEditor& Editor);

    // The list

    /** Brings the list in Data up to date with what changed, and scrolls the selection into view when that changed */
    static void Refresh(FOutlinerData& Data, class MEditor& Editor, bool bPressed);

    /** Takes the selection change Serial; true once per unseen change */
    static bool Follow(FOutlinerData& Data, uint64 Serial, FEntity Primary);

    /** True when the list shows a tree: no search and no filter flatten it */
    [[nodiscard]] static bool IsTree(const FOutlinerData& Data) { return !HasFilters(Data) && Data.Search.IsEmpty(); }

    /** Fills the lines of List in order: flat while filtered, otherwise folders and roots */
    static void BuildLines(const FOutlinerData& Data, FOutlinerList& List);

    /** Unfolds Entity's parents and, while folders show, the folder of its root, so its line shows */
    static void UnfoldTo(FOutlinerData& Data, FEntity Entity);

    /** The place of Entity's line in List's lines, or IndexNone when it has none */
    [[nodiscard]] static int32 FindLine(const FOutlinerList& List, FEntity Entity);

    /** The place of Primary's line, or of Folder's line when Primary is not valid, or IndexNone */
    [[nodiscard]] static int32 FindSelectionLine(const FOutlinerList& List, FEntity Primary, FStringView Folder);

    /** The entities whose lines lie from From's to To's, folders skipped */
    [[nodiscard]] static TArray<FEntity> GetRange(const FOutlinerList& List, FEntity From, FEntity To);

    /** Widens the lines from InOutFirst to before InOutEnd, those in view, by the ones that are drawn anywhere: the line
        to scroll into view, and the one that is renamed */
    static void WidenLines(const FOutlinerData& Data, int32& InOutFirst, int32& InOutEnd);

    /** True once when Line is the line to scroll into view */
    [[nodiscard]] static bool TakeReveal(FOutlinerData& Data, int32 Line);

    /** How the panel draws the entity's line Line of the list in Data */
    [[nodiscard]] static FOutlinerEntityView DescribeEntity(const FOutlinerData& Data, class MEditor& Editor, const FOutlinerLine& Line);

    /** How the panel draws the folder's line Line of the list in Data */
    [[nodiscard]] static FOutlinerFolderView DescribeFolder(const FOutlinerData& Data, class MEditor& Editor, const FOutlinerLine& Line);

    /** What the panel says when there is nothing to list, or empty when the list has rows that show */
    [[nodiscard]] static FString GetEmptyMessage(class MEditor& Editor, const FOutlinerList& List);

    /** True when the list has entities but none passes the search and the filters */
    [[nodiscard]] static bool IsNothingShown(const FOutlinerList& List) { return !List.Rows.IsEmpty() && List.Shown == 0; }

    /** What the panel says when the search and the filters leave nothing */
    [[nodiscard]] static FString GetNoMatchMessage(const FOutlinerData& Data);

    /** The foot, such as "15 of 65", while the search or a filter narrows the list; empty otherwise */
    [[nodiscard]] static FString GetFootText(const FOutlinerData& Data, const FOutlinerList& List);

    // The bar

    /** How many filters are on, said by the filter button */
    [[nodiscard]] static int32 CountFilters(const FOutlinerData& Data);

    /** True when a filter is on, so the Filter button stands out */
    [[nodiscard]] static bool HasFilters(const FOutlinerData& Data) { return CountFilters(Data) > 0; }

    /** Turns every filter off and clears the search */
    static void ClearFilters(FOutlinerData& Data);

    /** The search */
    [[nodiscard]] static const FString& GetSearch(const FOutlinerData& Data) { return Data.Search; }

    /** Sets the search */
    static void SetSearch(FOutlinerData& Data, FStringView Text);

    /** True while the Type column shows */
    [[nodiscard]] static bool AreTypesShown(const FOutlinerData& Data) { return Data.bShowTypes; }

    /** True while the Id column shows */
    [[nodiscard]] static bool AreIdsShown(const FOutlinerData& Data) { return Data.bShowIds; }

    /** Adds an entity in the middle of the view */
    static void AddEntity(class MEditor& Editor);

    // What the user does to rows

    /** A click on Entity's row: alone, with Ctrl toggles it, with Shift selects the range */
    static void Click(FOutlinerData& Data, class MEditor& Editor, FEntity Entity, bool bCtrl, bool bShift);

    /** A right click on Entity's row: selects it unless already selected, so its menu acts on all */
    static void RightClick(FOutlinerData& Data, class MEditor& Editor, FEntity Entity);

    /** A click, or a right click, on Folder's row: the folder is selected */
    static void ClickFolder(FOutlinerData& Data, class MEditor& Editor, FStringView Folder);

    /** Hides Entity in the editor's viewport, or shows it again */
    static void ToggleHidden(class MEditor& Editor, FEntity Entity);

    /** Folds Entity's children, or unfolds them */
    static void ToggleFolded(FOutlinerData& Data, FEntity Entity);

    /** Folds Folder's content, or unfolds it */
    static void ToggleFolded(FOutlinerData& Data, FStringView Folder);

    // Menus

    /** The Filter menu */
    [[nodiscard]] static TArray<FMenuItem> BuildFilterMenu(const FOutlinerData& Data, class MEditor& Editor);

    /** The More menu: the columns, folders, and folding everything while the list is a tree */
    [[nodiscard]] static TArray<FMenuItem> BuildMoreMenu(const FOutlinerData& Data);

    /** The menu of Entity's row, which acts on every selected entity */
    [[nodiscard]] static TArray<FMenuItem> BuildEntityMenu(FOutlinerData& Data, class MEditor& Editor, FEntity Entity);

    /** The menu of Folder's row */
    [[nodiscard]] static TArray<FMenuItem> BuildFolderMenu(const FOutlinerData& Data, class MEditor& Editor, FStringView Folder);

    /** The menu of the empty space */
    [[nodiscard]] static TArray<FMenuItem> BuildEmptyMenu(class MEditor& Editor);

    /** Runs what was chosen in a menu or among the chips; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunMenuItem(
        FOutlinerData& Data, class MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice);

    // Renaming in place

    /** Starts renaming the selected entity, with the Outliner in front */
    static void StartRename(FOutlinerData& Data, class MEditor& Editor);

    /** True when the rename can start: an entity is selected and the game does not play */
    [[nodiscard]] static bool CanRename(class MEditor& Editor);

    /** True when Line, a line of the list in Data, is the entity being renamed */
    [[nodiscard]] static bool IsRenaming(const FOutlinerData& Data, const FOutlinerLine& Line);

    /** True once after a rename starts, so the field takes the keyboard */
    [[nodiscard]] static bool TakeRenameFocus(FOutlinerData& Data);

    /** Ends the rename; another Name than the entity's is given to it through the command */
    static void EndRename(FOutlinerData& Data, class MEditor& Editor, FStringView Name);

    // The Scenes panel

    /** The line over the scenes, such as "2 scenes in Content/Scenes" */
    [[nodiscard]] static FString DescribeScenes(TArrayView<const FSceneChoice> Scenes);

    /** A note when the open scene is not saved yet, or empty */
    [[nodiscard]] static FStringView GetScenesNote(class MEditor& Editor);

    /** True while scenes can be opened and made: the game does not play */
    [[nodiscard]] static bool CanChangeScene(class MEditor& Editor);

    /** Shows the scene Scene when it is the open one; opens it otherwise, asking first when work would be lost */
    static void OpenScene(class MEditor& Editor, FAssetId Scene);
};
