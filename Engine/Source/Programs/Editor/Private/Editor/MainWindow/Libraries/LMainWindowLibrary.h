#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/MainWindow/Types/FMainWindowData.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// The main window's library: menu bar, play controls, tool bar, status bar and dialogs
class LMainWindowLibrary final
{
public: // Functions
    LMainWindowLibrary() = delete;

    /** The items of the menu Menu */
    [[nodiscard]] static TArray<FMenuItem> BuildMenu(class MEditor& Editor, EMainMenu Menu);

    /** The items of the menu named Name: File, Edit, Entity, Window, Help, Build or Play */
    [[nodiscard]] static TResult<TArray<FMenuItem>> BuildMenuByName(class MEditor& Editor, FStringView Name);

    /** The play options beside Play: play in the viewport, play from here, and the time scale */
    [[nodiscard]] static TArray<FMenuItem> BuildPlayOptions(class MEditor& Editor);

    /** Runs what was chosen in one of the main window's menus; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunMenuItem(class MEditor& Editor, const FMenuItem& Item);

    /** The play controls: Play or Pause, one fixed step, Stop */
    [[nodiscard]] static FPlayControlsView GetPlayControls(class MEditor& Editor);

    /** Plays, or pauses while playing */
    static void PressPlay(class MEditor& Editor);

    /** The end of the bar: Save, then Build & Run Game with the configuration */
    [[nodiscard]] static FToolbarView GetToolbar(class MEditor& Editor);

    /** Starts Build & Run Game, or cancels the running build */
    static void PressBuild(class MEditor& Editor);

    /** The status bar */
    [[nodiscard]] static FStatusBarView GetStatusBar(class MEditor& Editor);

    /** The documents' row: the open scenes and prefabs, then the panels in the documents' area */
    [[nodiscard]] static FDocumentRowView GetDocumentRow(class MEditor& Editor);

    /** Brings Tab to the front */
    static void ShowTab(class MEditor& Editor, const FDocumentRowTab& Tab);

    /** Closes Tab */
    static void CloseTab(class MEditor& Editor, const FDocumentRowTab& Tab);

    /** Closes every closable tab of Row but Kept */
    static void CloseOtherTabs(class MEditor& Editor, const FDocumentRowView& Row, int32 Kept);

    /** Moves Tab's panel out into a window of its own; a scene or prefab stays */
    static void UndockTab(class MEditor& Editor, const FDocumentRowTab& Tab);

    /** How far the documents' row is scrolled, in pixels */
    [[nodiscard]] static float GetTabScroll(const class MEditor& Editor);

    /** Notes that the mouse went down on tab Index */
    static void PressTab(class MEditor& Editor, int32 Index);

    /** Follows the pressed tab while the mouse is held: out of the row, Outside, it undocks */
    static void DragTab(class MEditor& Editor, const FDocumentRowView& Row, bool bHeld, bool bOutside);

    /** Scrolls the row by Wheel notches and to tab Active; returns how much of Room the tabs fill */
    static float ScrollTabs(class MEditor& Editor, TArrayView<const float> Widths, int32 Active, float Room, float Wheel);

    /** The configuration and the compiler that built this editor, such as "Debug · Clang 23.1" */
    [[nodiscard]] static FString GetBuildText();

    /** Asks for the failed build's dialog in the next frame */
    static void ShowBuildFailed(class MEditor& Editor);

    /** The dialog to open in this frame, once: the failed build's, About, or none */
    [[nodiscard]] static FStringView TakeDialogToOpen(class MEditor& Editor);

    /** The id of the failed build's dialog */
    static constexpr FStringView BuildFailedId = "Toolbar.BuildFailed";

    /** The id of the About dialog */
    static constexpr FStringView AboutId = "Toolbar.About";

    /** What the failed build's dialog says */
    [[nodiscard]] static FBuildFailedView GetBuildFailed(class MEditor& Editor);

    /** What About says */
    [[nodiscard]] static FAboutView GetAbout(class MEditor& Editor);

private: // Variables
    /** How far one notch of the wheel scrolls the documents' row, in pixels */
    static constexpr float TabWheelStep = 60.0f;

private: // Functions
    /** An item of the main window's own */
    [[nodiscard]] static FMenuItem Action(FStringView Label, EMainWindowAction Action, FStringView Value = {},
        bool bEnabled = true, bool bChecked = false, FStringView Shortcut = {});

    /** The File menu: a new scene, one of the project's, saving */
    [[nodiscard]] static TArray<FMenuItem> BuildFileMenu(class MEditor& Editor);

    /** The Edit menu; Undo and Redo name what they take back or make again */
    [[nodiscard]] static TArray<FMenuItem> BuildEditMenu(class MEditor& Editor);

    /** The Entity menu, acting on the selected entity */
    [[nodiscard]] static TArray<FMenuItem> BuildEntityMenu(class MEditor& Editor);

    /** The Window menu: the listed panels of the editor's groups, then Debug */
    [[nodiscard]] static TArray<FMenuItem> BuildWindowMenu(class MEditor& Editor);

    /** The menu of Build & Run Game: Build, the configurations and the restarts */
    [[nodiscard]] static TArray<FMenuItem> BuildBuildMenu(class MEditor& Editor);

    /** The Help menu: the documents and About */
    [[nodiscard]] static TArray<FMenuItem> BuildHelpMenu();

    /** The item that shows or closes Panel, checked while it is open */
    [[nodiscard]] static FMenuItem PanelItem(class MEditor& Editor, const struct FUIPanel& Panel);

    /** The main window's state, held by the toolbar */
    [[nodiscard]] static struct FMainWindowData& GetData(const class MEditor& Editor);
};
