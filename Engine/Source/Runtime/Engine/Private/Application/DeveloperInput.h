#pragma once

#include "CoreMinimal.h"
#include "Input/InputActions.h"

#if !ENGINE_BUILD_SHIPPING

// The Input panel of Debug and Development builds: the gamepad in use, the contexts (which
// can be turned on and off to try them), every action with its live value and bindings, and
// what happened to the actions recently, including inputs that a context consumed
//
// Owner of:   the recent action events
// Writes:     Start, Stop, Update
// Reads:      nothing
// Events:     none
// Uses:       the application's input and UI
// Saved:      nothing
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

    /** Draws a round pad with a dot at a two-axis action's value, and its name and value below */
    static void DrawPad(const struct FInputActionInfo& Action);

    /** Draws a lamp card Width pixels wide: a dot, the action's name, and whether it is idle, triggered or off */
    static void DrawLamp(const struct FInputActionInfo& Action, float Width);

    /** The line for an event in the recent list, such as "Keyboard.W → Move" */
    [[nodiscard]] static FString FormatEvent(const struct FInputActionEvent& Event);

private: // Variables
    /** The most events kept */
    static constexpr int32 MaxEvents = 60;

    /** The application, which owns the developer tools */
    class MApplication& Application;

    /** True between Start and Stop */
    bool bStarted = false;

    /** Recent events, oldest first */
    TArray<FInputActionEvent> Events;
};

#endif
