#pragma once

#include "Core/CoreMinimal.h"

// What presses
enum class EPointerKind : uint8
{
    Mouse,  // A mouse button
    Finger, // A finger on a touch screen
};

// One press, by a mouse button or a finger, from when it goes down until it goes up. It belongs to one thing all that time
struct FPointer final
{
    /** The number that no other press of this run has */
    uint32 Id = 0;

    /** What presses */
    EPointerKind Kind = EPointerKind::Mouse;

    /** The platform's number of the button or the finger */
    uint64 Device = 0;

    /** Where it went down, in window points */
    FVector2 Start;

    /** Where it is, in window points */
    FVector2 Position;

    /** Where it was in the last frame, in window points */
    FVector2 LastPosition;

    /** How long it has been down, in seconds */
    float Seconds = 0.0f;

    /** True from when it went farther from its start than a tap may; it stays so when it comes back */
    bool bMoved = false;

    /** True in the frame that it goes up */
    bool bEnded = false;

    /** True when it ends without counting, such as when the system takes the finger or what it holds is gone */
    bool bCanceled = false;

    /** True when it belongs to a screen or a tool, also after that is gone. The game's actions do not see it */
    bool bClaimed = false;

    /** What it belongs to; null for the game */
    class MPointerOwner* Owner = nullptr;
};
