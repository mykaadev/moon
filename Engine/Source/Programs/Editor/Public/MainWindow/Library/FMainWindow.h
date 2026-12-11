#pragma once

#include "CoreMinimal.h"
#include "MainWindow/Data/FMainWindowData.h"
#include "Menus/Data/FMenuItem.h"
#include "Menus/Library/FMenus.h"

// The main window's library: the menu bar, play controls, tool bar, status bar and dialogs as
// views and menu items, and what their buttons and items do
class FMainWindow final
{
public: // Functions
    FMainWindow() = delete;

    /** The items of the menu Menu */
    [[nodiscard]] static TArray<FMenuItem> BuildMenu(class MEditor& Editor, EMainMenu Menu);

    /** The items of the menu named Name: File, Edit, Entity, Window, Help, Build or Play */
    [[nodiscard]] static TResult<TArray<FMenuItem>> BuildMenuByName(class MEditor& Editor, FStringView Name);

    /** The play options beside Play: play in the viewport, play from here, and the time scale */
    [[nodiscard]] static TArray<FMenuItem> BuildPlayOptions(class MEditor& Editor);

    /** Runs what was chosen in one of the main window's menus */
    [[nodiscard]] static FRunResult RunMenuItem(class MEditor& Editor, const FMenuItem& Item);

    /** The play controls: Play or Pause, one fixed step, Stop */
    [[nodiscard]] static FPlayControlsView GetPlayControls(class MEditor& Editor);

    /** Plays, or pauses while playing */
    static void PressPlay(class MEditor& Editor);

    /** The end of the bar: Save, then Build & Run with the configuration */
    [[nodiscard]] static FToolbarView GetToolbar(class MEditor& Editor);

    /** Starts Build & Run, or cancels the running build */
    static void PressBuild(class MEditor& Editor);

    /** The status bar */
    [[nodiscard]] static FStatusBarView GetStatusBar(class MEditor& Editor);

    /** The configuration and the compiler that built this editor, such as "Debug · GCC 16.2" */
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

    /** The Window menu: the listed panels of the editor's groups, then Debug with every other listed panel */
    [[nodiscard]] static TArray<FMenuItem> BuildWindowMenu(class MEditor& Editor);

    /** The menu of Build & Run: Build, the configurations and the restarts */
    [[nodiscard]] static TArray<FMenuItem> BuildBuildMenu(class MEditor& Editor);

    /** The Help menu: the documents and About */
    [[nodiscard]] static TArray<FMenuItem> BuildHelpMenu();

    /** The item that shows or closes Panel, checked while it is open: its toggle command when it has one */
    [[nodiscard]] static FMenuItem PanelItem(class MEditor& Editor, const struct FUIPanel& Panel);

    /** True when the Window menu lists the panels of Group at its top rather than under Debug */
    [[nodiscard]] static bool IsMainGroup(FStringView Group);

    /** The main window's state, held by the toolbar */
    [[nodiscard]] static struct FMainWindowData& GetData(const class MEditor& Editor);
};
