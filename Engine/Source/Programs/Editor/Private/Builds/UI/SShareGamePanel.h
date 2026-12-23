#pragma once

#include "Builds/BuildsTypes.h"
#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"

// The Zip Project window: what goes out, each step, and why one stopped
class SShareGamePanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::ShareGame;

    /** The window of InEditor */
    explicit SShareGamePanel(class MEditor& InEditor);

private: // Functions
    /** Draws the window */
    void Draw();

    /** The icon, the name and the version, with the buttons on the right */
    void DrawGame();

    /** One row for each step */
    static void DrawSteps(const TArray<FShareStep>& Steps);

    /** Why it stopped, and the button that shows where to fix it */
    void DrawErrors();

    /** Runs Line and tells when it fails */
    void Run(FStringView Line);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the window shows */
    FShareGameView View;

    /** When the project file is next read, in run seconds */
    double NextReadSeconds = 0.0;
};
