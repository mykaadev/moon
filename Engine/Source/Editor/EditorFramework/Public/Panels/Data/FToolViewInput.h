#pragma once

#include "CoreMinimal.h"

// What the mouse does over the picture of the viewport in a frame, for a tool that works on the scene
struct FToolViewInput final
{
    /** The sight line under the mouse, in the shown world; its direction has a length of 1 */
    FVector RayStart;
    FVector RayDirection;

    /** True while the mouse is over the picture, and over nothing on top of it */
    bool bOver = false;

    /** True while the left button, pressed on the picture, is held, also once the mouse left it */
    bool bHeld = false;

    /** True while Shift is held */
    bool bShift = false;

    /** True while Ctrl is held */
    bool bCtrl = false;

    /** How long the frame is, in seconds */
    float DeltaTime = 0.0f;
};
