#pragma once

#include "CoreMinimal.h"
#include "SceneProblems.h"

// The drawer along the bottom of the editor: tabs for the Content (the project's assets),
// the Output (the log), the recent Commands, with who ran them, and the Problems of the
// scene, with a fix for each. A count beside a tab says how many are new or waiting. Hide or
// show it with Ctrl Space; hidden, only its tabs show
//
// Owner of:   the chosen tab, whether the drawer is open, the problems found last
// Writes:     Draw, Toggle, ShowTab
// Reads:      IsOpen, GetProblems
// Events:     none
// Uses:       the editor's Content Browser, the Output Log panel, the commands, the scene, the UI layer
// Saved:      nothing
class SEditorDrawer final
{
public: // Types
    /** A tab of the drawer */
    enum class ETab : uint8
    {
        Content,
        Output,
        Commands,
        Problems,
    };

public: // Functions
    /** The drawer of InEditor */
    explicit SEditorDrawer(class MEditor& InEditor);

    /** Draws the drawer; call it each frame, after the status bar */
    void Draw();

    /** Hides or shows the drawer */
    void Toggle() { bOpen = !bOpen; }

    /** Opens the drawer on Tab */
    void ShowTab(ETab Tab);

    /** True while the drawer is open */
    [[nodiscard]] bool IsOpen() const { return bOpen; }

    /** The problems of the edit world, found again when it changes */
    [[nodiscard]] const TArray<FSceneProblem>& GetProblems();

private:
    /** Draws the tab strip and the hide button; true when the content shows */
    void DrawTabs();

    /** Draws the recent commands */
    void DrawCommands();

    /** Draws the problems */
    void DrawProblems();

    /** How long ago Time was, such as "now" or "4 min" */
    [[nodiscard]] static FString FormatAge(double Time);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The tab that shows */
    ETab Tab = ETab::Content;

    /** True while the drawer is open */
    bool bOpen = true;

    /** How many command runs the Commands tab has shown */
    int32 SeenRuns = 0;

    /** The problems found last */
    TArray<FSceneProblem> Problems;

    /** The history's change count when the problems were found */
    uint64 ProblemsAt = UINT64_MAX;

    /** The frame the problems were found at, so they are found again now and then */
    uint64 ProblemsFrame = 0;
};
