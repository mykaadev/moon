#pragma once

#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/FViewportData.h"

// The viewport's commands: the tools, the view modes and views, focus, snap to floor, the
// layout, the bookmarks and piloting, each with its keys
//
//     FViewportCommands::Register(Data, Editor);
class FViewportCommands final
{
public: // Functions
    FViewportCommands() = delete;

    /** Registers every viewport command, acting on Data */
    static void Register(FViewportData& Data, class MEditor& Editor);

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
    static void RegisterTools(FViewportData& Data, class MEditor& Editor);

    /** Registers the view mode, focus and 2D plane commands */
    static void RegisterLooks(FViewportData& Data, class MEditor& Editor);

    /** Registers snap to floor, camera from view and the gizmo's space */
    static void RegisterEdits(FViewportData& Data, class MEditor& Editor);

    /** Registers the layout command and the commands that set and go to each bookmark */
    static void RegisterBookmarks(FViewportData& Data, class MEditor& Editor);

    /** Registers the commands that start and stop piloting a camera */
    static void RegisterPiloting(FViewportData& Data, class MEditor& Editor);

    /** Registers one command per view, such as view.top */
    static void RegisterViews(FViewportData& Data, class MEditor& Editor);

    /**
     * Registers Command, which moves or reads the view: before it runs, the open document gets its first look, so what
     * it does before the first frame stays
     */
    static void RegisterViewCommand(FViewportData& Data, class MEditor& Editor, FCommandDesc Command);
};
