#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Builds/Types/BuildsTypes.h"

// Draws the panel of MShareGameTool
class WShareGamePanelWidget final
{
public: // Functions
    /** Draws for MShareGameTool */
    explicit WShareGamePanelWidget(class MEditor& InEditor);

    /** Draws the window */
    void Draw();

private: // Functions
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
