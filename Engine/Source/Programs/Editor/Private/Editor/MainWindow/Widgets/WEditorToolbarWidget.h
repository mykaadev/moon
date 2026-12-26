#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/MainWindow/Types/MainWindowTypes.h"
#include "Editor/MainWindow/Widgets/WDocumentRowWidget.h"

// Draws the editor's menu bar: menus, play controls, palette, Save, Build & Run Game; then the documents' row
class WEditorToolbarWidget final
{
public: // Functions
    /** The menu bar of InEditor */
    explicit WEditorToolbarWidget(class MEditor& InEditor);

    /** Draws the bar and its dialogs, each frame */
    void Draw();

private:
    /** Draws the menus */
    void DrawMenus();

    /** Draws the main window's menu Menu under Label */
    void DrawLibraryMenu(FStringView Label, EMainMenu Menu);

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<struct FMenuItem>& Items);

    /** Draws Play and its options, and Step and Stop while the game plays */
    void DrawPlayControls(float EndWidth);

    /** Draws the end of the bar, EndWidth pixels wide, with the command bar BarWidth wide */
    void DrawBarEnd(const FToolbarView& Bar, float EndWidth, float BarWidth);

    /** Opens a dialog the library asked for, and draws the dialogs */
    void DrawDialogs();

    /** Draws the failed build's dialog: its first errors and the way to the whole output */
    void DrawBuildFailedDialog();

    /** Draws About: the program, its build and its folders */
    void DrawAboutDialog();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The row of documents under the bar */
    WDocumentRowWidget Row;
};
