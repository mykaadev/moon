#pragma once

#include "Core/CoreMinimal.h"

// How fingers become taps, swipes and drags, such as touch.TapSeconds
struct FTouchSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "touch";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Touch";

    /** True when the left mouse button counts as a finger in the game */
    MPROPERTY(Setting, Tooltip("The left mouse button is a finger in the game, to try touch without a touch screen"))
    bool bMouseIsFinger = false;

    /** The longest time of a tap */
    MPROPERTY(Setting, ClampMin(0.05f), Units("s"), Tooltip("A finger that stays longer is no tap"))
    float TapSeconds = 0.3f;

    /** How far a finger may go in a tap, in points on a display of usual sharpness */
    MPROPERTY(Setting, ClampMin(1.0f), Units("px"), Tooltip("A finger that goes farther is no tap. It is the same length on each display"))
    float TapDistance = 12.0f;

    /** How far a finger goes in a swipe, in points on a display of usual sharpness */
    MPROPERTY(Setting, ClampMin(1.0f), Units("px"), Tooltip("How far a quick finger goes to be a swipe. It is the same length on each display"))
    float SwipeDistance = 48.0f;

    /** The longest time that a swipe takes for its distance */
    MPROPERTY(Setting, ClampMin(0.05f), Units("s"), Tooltip("A finger that takes longer for the distance of a swipe drags"))
    float SwipeSeconds = 0.25f;
};
