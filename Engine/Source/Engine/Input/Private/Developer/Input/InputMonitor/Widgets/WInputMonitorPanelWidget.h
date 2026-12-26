#pragma once

#include "Core/CoreMinimal.h"

// The Input Monitor panel: gamepad, contexts, actions with live values, and recent events
class WInputMonitorPanelWidget final
{
public: // Functions
    /** The panel of InTool */
    explicit WInputMonitorPanelWidget(class SInputMonitorToolSubsystem& InTool);

    /** Draws the panel, each frame while it is open */
    void Draw();

private:
    /** Draws the input contexts, each with a box to turn it on or off */
    void DrawContexts();

    /** Draws each two-axis action as a pad, then every other action as a lamp */
    void DrawActions();

    /** Draws the recent action events, newest first */
    void DrawEvents();

    /** Draws a round pad with a dot at a two-axis action's value, and its name and value below */
    static void DrawPad(const struct FInputActionInfo& Action);

    /** Draws a lamp card Width pixels wide for an action */
    static void DrawLamp(const struct FInputActionInfo& Action, float Width);

private: // Variables
    /** The tool, which holds the input and the events */
    class SInputMonitorToolSubsystem& Tool;
};
