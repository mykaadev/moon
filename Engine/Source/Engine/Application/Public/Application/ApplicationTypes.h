#pragma once

#include "CoreMinimal.h"

// How Debug and Development builds show the developer tools: the panels (Stats, Output Log,
// Insights, Console Variables, Input) and the console
enum class EDeveloperTools : uint8
{
    None,    // no developer tools, as in the Launcher, whose whole window is UI
    Overlay, // a menu bar and the panels over the game, shown and hidden with the developer key
    Docked,  // the panels only, always shown, for a client that draws its own menu bar, such as the editor
};

// A mouse click that an automated run makes, at a frame and a window point
struct FScriptedClick final
{
    /** The frame the button goes down; it comes up in the next */
    uint64 Frame = 0;

    /** Where, in window points */
    FVector2 Position{};

    /** True for the right button, false for the left */
    bool bRight = false;

    /** True to move the mouse there and press nothing, such as to show a tooltip or to carry a drag */
    bool bMoveOnly = false;

    /** True to press the left button there and hold it, for a drag */
    bool bPressOnly = false;

    /** True to let the left button go there, ending a drag */
    bool bReleaseOnly = false;
};
