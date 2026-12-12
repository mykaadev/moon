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

// What a scripted click does with the mouse
enum class EScriptedClickType : uint8
{
    Left,  // presses the left button at its frame and lets it go in the next
    Right, // the same with the right button
    Move,  // moves the mouse there and presses nothing, such as to show a tooltip or to carry a drag
    Down,  // presses the left button and holds it, for a drag
    Up,    // lets the left button go, ending a drag
};

// A mouse click that an automated run makes, at a frame and a window point
struct FScriptedClick final
{
    /** The frame the button goes down, or the mouse moves */
    uint64 Frame = 0;

    /** Where, in window points */
    FVector2 Position{};

    /** What it does */
    EScriptedClickType Type = EScriptedClickType::Left;
};
