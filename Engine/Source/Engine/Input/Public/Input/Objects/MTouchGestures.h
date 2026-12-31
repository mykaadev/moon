#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/FInputDeviceState.h"
#include "Input/Types/FPointer.h"
#include "Input/Types/FTouchSettings.h"

// What the game asks of the fingers in a frame
struct FTouchInput final
{
    /** The presses; only fingers that belong to the game count */
    TArrayView<const FPointer> Pointers;

    /** The times and distances */
    const FTouchSettings& Settings;

    /** Window points for one point on a display of usual sharpness */
    float Scale = 1.0f;

    /** The height of the game's picture, in window points */
    float PictureHeight = 1.0f;

    /** True when an action reads swipes. Without them a finger drags as soon as it is no tap */
    bool bSwipes = true;
};

// Makes taps, swipes and drags of fingers. Each finger does one of them: the first that is sure
class MTouchGestures final
{
public: // Functions
    /** Writes to OutDevices what the fingers of Input do in this frame */
    void Update(const FTouchInput& Input, FInputDeviceState& OutDevices);

private: // Types
    /** A finger that does something already */
    struct FFinger final
    {
        /** The number of its press */
        uint32 Pointer = 0;

        /** True while it drags; false after a swipe, when it does no more */
        bool bDrags = false;
    };

private: // Functions
    /** The input for a swipe that went by Way, whose Y points down */
    [[nodiscard]] static ETouchInput GetSwipe(FVector2 Way);

private: // Variables
    /** The fingers that are sure */
    TArray<FFinger> Fingers;
};
