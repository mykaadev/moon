#pragma once

#include "Core/CoreMinimal.h"

// The names that the ready-made parts look for in the project's input actions
struct FGameplayActions final
{
    /** The context that holds them, on while a player is in control */
    static constexpr FStringView Play = "Play";

    /** Walks: an Axis2D, X right and Y forward */
    static constexpr FStringView Move = "Move";

    /** Held to run: a Bool */
    static constexpr FStringView Run = "Run";

    /** Jumps: a Bool */
    static constexpr FStringView Jump = "Jump";

    /** Turns the camera: a Delta2D in degrees, X right and Y up */
    static constexpr FStringView Look = "Look";
};