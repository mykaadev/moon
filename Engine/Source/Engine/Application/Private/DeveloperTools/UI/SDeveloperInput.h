#pragma once

#include "CoreMinimal.h"
#include "DeveloperTools/Data/FDeveloperInputData.h"
#include "Input/MInputActions.h"

#if !ENGINE_BUILD_SHIPPING

// The Input panel of Debug and Development builds: the gamepad in use, the contexts (which
// can be turned on and off to try them), every action with its live value and bindings, and
// what happened to the actions recently, including inputs that a context consumed
class SDeveloperInput final
{
public: // Functions
    /** Constructor */
    explicit SDeveloperInput(class MApplication& InApplication);

    /** Checks that Stop was called */
    ~SDeveloperInput();

    SDeveloperInput(const SDeveloperInput&) = delete;
    SDeveloperInput& operator=(const SDeveloperInput&) = delete;

    /** Adds the Input panel */
    void Start();

    /** Removes the Input panel */
    void Stop();

    /** Keeps the events of this frame. The developer tools call it once per frame */
    void Update();

private:
    /** Draws the Input panel */
    void DrawPanel();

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
    /** The application */
    class MApplication& Application;

    /** The panel's state, which only the FDeveloperInput library writes */
    FDeveloperInputData Data;
};

#endif
