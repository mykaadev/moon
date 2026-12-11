#pragma once

#include "CoreMinimal.h"
#include "MainWindow/Data/FMainWindowData.h"
#include "MainWindow/MainWindowTypes.h"
#include "Panels/MEditorTool.h"

// The editor's menu bar: the crescent and the project, the menus, the play controls in the middle, the
// palette, Save, and Build & Run with its configuration at the end; and its dialogs
class SEditorToolbar final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId{"Editor.Toolbar"};

    /** The menu bar of InEditor */
    explicit SEditorToolbar(class MEditor& InEditor);

    /** Draws the bar and its dialogs, each frame */
    void DrawOverlay() override;

    /** The main window's state, written only by its library */
    [[nodiscard]] FMainWindowData& GetData() { return Data; }

private:
    /** Draws the menus */
    void DrawMenus();

    /** Draws the main window's menu Menu under Label */
    void DrawLibraryMenu(FStringView Label, EMainMenu Menu);

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<struct FMenuItem>& Items);

    /** Draws Play and its options, and Step and Stop while the game plays, in the middle of what EndWidth leaves */
    void DrawPlayControls(float EndWidth);

    /** Draws the end of the bar, EndWidth pixels wide, with a palette button PaletteWidth wide */
    void DrawBarEnd(const FToolbarView& Bar, float EndWidth, float PaletteWidth);

    /** Draws the field-like button that opens the command palette, Width pixels wide */
    void DrawPaletteButton(float Width);

    /** Opens a dialog the library asked for, and draws the dialogs */
    void DrawDialogs();

    /** Draws the failed build's dialog: its first errors and the way to the whole output */
    void DrawBuildFailedDialog();

    /** Draws About: the program, its build and its folders */
    void DrawAboutDialog();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The main window's state */
    FMainWindowData Data;
};
