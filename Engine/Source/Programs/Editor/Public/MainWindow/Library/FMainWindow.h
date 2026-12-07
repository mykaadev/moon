#pragma once

#include "Common/Data/FMenuItem.h"
#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "MainWindow/Data/FMainWindowData.h"

// The main window's library: the menu bar, play controls, tool bar, status bar and dialogs as
// views and menu items, and what their buttons and items do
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

    /** The play controls: Play or Pause, one fixed step, Stop */
    [[nodiscard]] static FPlayControlsView GetPlayControls(class MEditor& Editor);

    /** Plays, or pauses while playing */
    static void PressPlay(class MEditor& Editor);

    /** Runs one fixed step of the paused game */
    static void PressStep(class MEditor& Editor);

    /** Stops playing */
    static void PressStop(class MEditor& Editor);

    /** The end of the bar: save, configuration, build */
    [[nodiscard]] static FToolbarView GetToolbar(class MEditor& Editor);

    /** Saves every open document */
    static void PressSave(class MEditor& Editor);

    /** Starts Build & Run, or cancels the running build */
    static void PressBuild(class MEditor& Editor);

    /** Shows the Insights panel */
    static void ShowInsights(class MEditor& Editor);

    /** Opens the command palette */
    static void OpenPalette(class MEditor& Editor);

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

    /** Shows the build output panel */
    static void ShowOutput(class MEditor& Editor);

    /** What About says */
    [[nodiscard]] static FAboutView GetAbout(class MEditor& Editor);
};
