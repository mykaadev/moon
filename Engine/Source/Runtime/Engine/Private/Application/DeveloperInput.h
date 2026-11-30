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
class MDeveloperInput final
{
public: // Functions
    /** Constructor */
    explicit MDeveloperInput(class MApplication& InApplication);

    /** Checks that Stop was called */
    ~MDeveloperInput();

    MDeveloperInput(const MDeveloperInput&) = delete;
    MDeveloperInput& operator=(const MDeveloperInput&) = delete;

    /** Adds the Input panel */
    void Start();

    /** Removes the Input panel */
    void Stop();

    /** Keeps the events of this frame. The developer tools call it once per frame */
    void Update();

private:
    /** Draws the Input panel */
    void DrawPanel();

    /** Draws a small square with a dot at a 2D action's value */
    static void DrawStick(FStringView Id, FVector2 Value);

private: // Variables
    /** The most events kept */
    static constexpr int32 MaxEvents = 60;

    /** The application, which owns the developer tools */
    class MApplication& Application;

    /** True between Start and Stop */
    bool bStarted = false;

    /** Recent events, oldest first */
    TArray<FInputActionEvent> Events;

    /** The frame of each recent event */
    TArray<uint64> EventFrames;
};

#endif
