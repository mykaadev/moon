#pragma once

#include "CoreMinimal.h"

// The Input Monitor panel: the gamepad in use, the contexts (which can be turned on and off to
// try them), every action with its live value and bindings, and what happened to the actions
// recently, including inputs that a context consumed. Its tool holds what it shows
class SInputMonitorPanel final
{
public: // Functions
    /** The panel of InTool */
    explicit SInputMonitorPanel(class MInputMonitorTool& InTool);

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

    /** Draws a lamp card Width pixels wide: a dot, the action's name, and whether it is idle, triggered or off */
    static void DrawLamp(const struct FInputActionInfo& Action, float Width);

private: // Variables
    /** The tool, which holds the input and the events */
    class MInputMonitorTool& Tool;
};
