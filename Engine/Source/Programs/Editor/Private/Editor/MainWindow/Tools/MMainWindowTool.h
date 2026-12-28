#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Editor/MainWindow/Types/FMainWindowData.h"
#include "Editor/MainWindow/Widgets/WEditorToolbarWidget.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's main window as a tool: it holds the window state and draws the menu bar
class MMainWindowTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Toolbar");

    /** The main window of InEditor */
    explicit MMainWindowTool(class MEditor& InEditor);

    /** Draws the bar and its dialogs, each frame */
    void DrawOverlay() override;

    /** The items of the menu Menu */
    [[nodiscard]] TArray<FMenuItem> BuildMenu(EMainMenu Menu);

    /** The items of the menu named Name: File, Edit, Entity, Window, Help, Build or Play */
    [[nodiscard]] TResult<TArray<FMenuItem>> BuildMenuByName(FStringView Name);

    /** The play options beside Play: play in the viewport, play from here, and the time scale */
    [[nodiscard]] TArray<FMenuItem> BuildPlayOptions();

    /** Runs what was chosen in one of the main window's menus; the text to show, empty for none */
    [[nodiscard]] TResult<FString> RunMenuItem(const FMenuItem& Item);

    /** The play controls: Play or Pause, one fixed step, Stop */
    [[nodiscard]] FPlayControlsView GetPlayControls();

    /** Plays, or pauses while playing */
    void PressPlay();

    /** The end of the bar: Save, then Build & Run Game with the configuration */
    [[nodiscard]] FToolbarView GetToolbar();

    /** Starts Build & Run Game, or cancels the running build */
    void PressBuild();

    /** The status bar */
    [[nodiscard]] FStatusBarView GetStatusBar();

    /** The documents' row: the open scenes and prefabs, then the panels in the documents' area */
    [[nodiscard]] FDocumentRowView GetDocumentRow();

    /** Brings Tab to the front */
    void ShowTab(const FDocumentRowTab& Tab);

    /** Closes Tab */
    void CloseTab(const FDocumentRowTab& Tab);

    /** Closes every closable tab of Row but Kept */
    void CloseOtherTabs(const FDocumentRowView& Row, int32 Kept);

    /** Moves Tab's panel out into a window of its own; a scene or prefab stays */
    void UndockTab(const FDocumentRowTab& Tab);

    /** How far the documents' row is scrolled, in pixels */
    [[nodiscard]] float GetTabScroll() const;

    /** Notes that the mouse went down on tab Index */
    void PressTab(int32 Index);

    /** Follows the pressed tab while the mouse is held: out of the row, Outside, it undocks */
    void DragTab(const FDocumentRowView& Row, bool bHeld, bool bOutside);

    /** Scrolls the row by Wheel notches and to tab Active; returns how much of Room the tabs fill */
    float ScrollTabs(TArrayView<const float> Widths, int32 Active, float Room, float Wheel);

    /** The configuration and the compiler that built this editor, such as "Debug · Clang 23.1" */
    [[nodiscard]] static FString GetBuildText();

    /** Asks for the failed build's dialog in the next frame */
    void ShowBuildFailed();

    /** The dialog to open in this frame, once: the failed build's, About, or none */
    [[nodiscard]] FStringView TakeDialogToOpen();

    /** The id of the failed build's dialog */
    static constexpr FStringView BuildFailedId = "Toolbar.BuildFailed";

    /** The id of the About dialog */
    static constexpr FStringView AboutId = "Toolbar.About";

    /** What the failed build's dialog says */
    [[nodiscard]] FBuildFailedView GetBuildFailed();

    /** What About says */
    [[nodiscard]] FAboutView GetAbout();

private: // Functions
    /** Registers the commands of the tool */
    void RegisterCommands();

    /** Brings panel of Arguments to the front, for panel.show */
    TResult<FCommandResult> RunShowPanel(const FCommandArguments& Arguments);

    /** Fails when a layout preset of the editor names a panel that is not registered, for layout.check */
    TResult<FCommandResult> RunCheckLayouts();

    /** An item of the main window's own */
    [[nodiscard]] static FMenuItem Action(FStringView Label, EMainWindowAction Action, FStringView Value = {},
        bool bEnabled = true, bool bChecked = false, FStringView Shortcut = {});

    /** The File menu: a new scene, one of the project's, saving */
    [[nodiscard]] TArray<FMenuItem> BuildFileMenu();

    /** The Edit menu; Undo and Redo name what they take back or make again */
    [[nodiscard]] TArray<FMenuItem> BuildEditMenu();

    /** The Entity menu, acting on the selected entity */
    [[nodiscard]] TArray<FMenuItem> BuildEntityMenu();

    /** The Window menu: the listed panels of the editor's groups, then Debug */
    [[nodiscard]] TArray<FMenuItem> BuildWindowMenu();

    /** The menu of Build & Run Game: Build, the configurations and the restarts */
    [[nodiscard]] TArray<FMenuItem> BuildBuildMenu();

    /** The Help menu: the documents and About */
    [[nodiscard]] static TArray<FMenuItem> BuildHelpMenu();

    /** The item that shows or closes Panel, checked while it is open */
    [[nodiscard]] FMenuItem PanelItem(const struct FUIPanel& Panel);

private: // Variables
    /** How far one notch of the wheel scrolls the documents' row, in pixels */
    static constexpr float TabWheelStep = 60.0f;

    /** The editor */
    class MEditor& Editor;

    /** The main window's state, written by its library */
    FMainWindowData Data;

    /** Draws the bar and its dialogs */
    WEditorToolbarWidget Toolbar;
};
