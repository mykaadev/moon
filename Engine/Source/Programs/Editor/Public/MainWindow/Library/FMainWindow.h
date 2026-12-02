#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "MainWindow/Data/FMainWindowData.h"

// The main window's library: the menus of the menu bar, the play controls, the end of the bar,
// the status bar, and the dialogs of a failed build and About, as views and menu items; and what
// their buttons and items do. The state is the editor's FMainWindowData
class FMainWindow final
{
public: // Functions
    FMainWindow() = delete;

    /** The items of the menu Menu */
    [[nodiscard]] static TArray<FMenuItem> BuildMenu(class MEditor& Editor, EMainMenu Menu);

    /** The items the View menu adds after the UI's own */
    [[nodiscard]] static TArray<FMenuItem> BuildViewItems(class MEditor& Editor);

    /** The build configurations, for the bar's configuration menu */
    [[nodiscard]] static TArray<FMenuItem> BuildConfigurationItems(class MEditor& Editor);

    /** The play options beside Play: play in the viewport, simulate, play from here, eject, and the time scale */
    [[nodiscard]] static TArray<FMenuItem> BuildPlayOptions(class MEditor& Editor);

    /** Runs what was chosen in one of the main window's menus */
    [[nodiscard]] static FMenus::FRunResult RunMenuItem(class MEditor& Editor, const FMenuItem& Item);

    /** The play controls, and their buttons: Play or Pause, one fixed step, Stop */
    [[nodiscard]] static FPlayControlsView GetPlayControls(class MEditor& Editor);
    static void PressPlay(class MEditor& Editor);
    static void PressStep(class MEditor& Editor);
    static void PressStop(class MEditor& Editor);

    /** The end of the bar, and its buttons */
    [[nodiscard]] static FToolbarView GetToolbar(class MEditor& Editor);
    static void PressSave(class MEditor& Editor);
    static void PressBuild(class MEditor& Editor);
    static void ShowInsights(class MEditor& Editor);
    static void ShowAgent(class MEditor& Editor);
    static void OpenPalette(class MEditor& Editor);

    /** The status bar */
    [[nodiscard]] static FStatusBarView GetStatusBar(class MEditor& Editor);

    /** The configuration and the compiler that built this editor, such as "Debug · GCC 16.2" */
    [[nodiscard]] static FString GetBuildText();

    /** Asks for the failed build's dialog in the next frame */
    static void ShowBuildFailed(class MEditor& Editor);

    /** The dialog to open in this frame, once: the failed build's, About, or none */
    [[nodiscard]] static FStringView TakeDialogToOpen(class MEditor& Editor);

    /** The ids of the dialogs */
    static constexpr FStringView BuildFailedId = "Toolbar.BuildFailed";
    static constexpr FStringView AboutId = "Toolbar.About";

    /** What the failed build's dialog says, and its Show Output */
    [[nodiscard]] static FBuildFailedView GetBuildFailed(class MEditor& Editor);
    static void ShowOutput(class MEditor& Editor);

    /** What About says */
    [[nodiscard]] static FAboutView GetAbout(class MEditor& Editor);
};
