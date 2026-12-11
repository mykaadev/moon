#pragma once

#include "CoreMinimal.h"
#include "Developer/UIInspector/Data/FUIInspectorData.h"
#include "Developer/UIInspector/UI/SUIInspectorPanel.h"
#include "Settings/TSetting.h"

// The UI inspector as a tool: it holds what the inspector picked and changed, keeps the widgets
// recording while its panel draws, applies the style tokens the user changed, and runs the
// inspector's commands. Its panel and its commands share it
class MUIInspectorTool final
{
public: // Functions
    /** The tool of the panels in InPanels, which opens code in the editor that InCodeEditor names */
    MUIInspectorTool(class MUIPanelRegistry& InPanels, TSetting<FString> InCodeEditor);

    /** Starts recording, applies the changed tokens and draws the panel, each frame while it is open */
    void Draw();

    /** What the inspector picked and changed, to read */
    [[nodiscard]] const FUIInspectorData& GetData() const { return Data; }

    /** The widgets the last frame recorded; empty before the first */
    [[nodiscard]] TArrayView<const struct FUIWidgetRecord> GetLastFrame() const;

    /** The code editor's command line, or empty when none is set */
    [[nodiscard]] FString GetCodeEditor() const;

    /** Runs ui.inspect: opens or closes the panel, or describes and picks the widget at a point of the last frame */
    [[nodiscard]] TResult<struct FCommandResult> RunInspect(const class MCommandArguments& Arguments);

    /** Runs ui.pick: opens the panel and starts a pick, or ends the pick going on */
    [[nodiscard]] TResult<struct FCommandResult> RunPick();

    /** Runs ui.code: opens the line of the widget the open panel shows */
    [[nodiscard]] TResult<struct FCommandResult> RunCode();

    /** Runs ui.style: changes a style token, or puts one or all back */
    [[nodiscard]] TResult<struct FCommandResult> RunStyle(const class MCommandArguments& Arguments);

    /** Starts a pick, or ends the one going on */
    void TogglePick();

    /** Ends the pick going on */
    void EndPick();

    /** Picks the widget at the end of Path */
    void Pick(TArrayView<const struct FUIWidgetRecord> Widgets, TArrayView<const int32> Path);

    /** Folds an open row or unfolds a folded one */
    void ToggleFold(const struct FUIInspectorRow& Row);

    /** True when the tree scrolls to Row in this frame */
    [[nodiscard]] bool TakeReveal(const struct FUIInspectorRow& Row);

    /** Keeps the line Open Code opens for Widget; none for null */
    void SetShown(const struct FUIWidgetRecord* Widget);

    /** Keeps Text as the user's value of Token */
    void EditToken(FStringView Token, FStringView Text);

    /** Puts Token back to its value before the first change */
    void ResetToken(FStringView Token);

    /** Puts every changed token back */
    void ResetTokens();

    /** Opens Line of File in the code editor. Returns what it opened, for people */
    [[nodiscard]] TResult<FString> OpenCode(FStringView File, int32 Line) const;

private: // Variables
    /** The panels, among them the inspector's */
    class MUIPanelRegistry& Panels;

    /** The setting that names the code editor */
    TSetting<FString> CodeEditor;

    /** What the inspector picked and changed; only the FUIInspector library writes it */
    FUIInspectorData Data;

    /** Draws the panel */
    SUIInspectorPanel Panel;
};
