#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's commands: the tools, the view modes and views, focus, snap to floor, the
// layout, the bookmarks and piloting, each with its keys
//
//     FViewportCommands::Register(Tool, Data, Editor);
class FViewportCommands final
{
public: // Functions
    FViewportCommands() = delete;

    /** Registers every viewport command through Tool, acting on Data */
    static void Register(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** The tools' buttons, with their keys */
    [[nodiscard]] static TArray<FViewportToolView> GetTools(const FViewportData& Data);

    /** The command id of View, such as "view.top" */
    [[nodiscard]] static FString GetViewCommandId(EEditorView View);

    /** The name of Tool, such as "Move" */
    [[nodiscard]] static FStringView GetToolTitle(EViewportTool Tool);

    /** Keeps the active pane's view in bookmark Slot of the active document */
    static TResult<FCommandResult> SetBookmark(FViewportData& Data, class MEditor& Editor, int32 Slot);

private:
    /** Registers the tool commands, one per tool */
    static void RegisterTools(class MEditorTool& Tool, FViewportData& Data);

    /** Registers the view mode, focus and 2D plane commands */
    static void RegisterLooks(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** Registers snap to floor, camera from view and the gizmo's space */
    static void RegisterEdits(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** Registers the layout command and the commands that set and go to each bookmark */
    static void RegisterBookmarks(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** Registers the commands that start and stop piloting a camera */
    static void RegisterPiloting(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** Registers one command per view, such as view.top */
    static void RegisterViews(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor);

    /** Draws every view in mode of Arguments, for view.mode */
    static TResult<FCommandResult> RunMode(class MEditor& Editor, const MCommandArguments& Arguments);

    /** Shows as many panes as panes of Arguments says, for view.layout */
    static TResult<FCommandResult> RunLayout(FViewportData& Data, class MEditor& Editor, const MCommandArguments& Arguments);

    /** Moves the view to bookmark Slot, which lets a piloted camera go, for view.goToBookmark1 and the others */
    static TResult<FCommandResult> RunGoToBookmark(FViewportData& Data, class MEditor& Editor, int32 Slot);

    /** Looks through entity of Arguments, or through the selection, for view.pilot */
    static TResult<FCommandResult> RunPilot(FViewportData& Data, class MEditor& Editor, const MCommandArguments& Arguments);

    /**
     * Registers Command, which moves or reads the view: before it runs, the open document gets its first look, so what
     * it does before the first frame stays
     */
    static void RegisterViewCommand(class MEditorTool& Tool, FViewportData& Data, class MEditor& Editor, FCommandDesc Command);
};
