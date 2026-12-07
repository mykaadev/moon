#pragma once

#include "CoreMinimal.h"

// What the HUD shows in one frame, worked out by the game from the rover, the camera and the
// delivery job. Headings and bearings are in degrees from north (+X) toward east (+Y)
struct FOutpostHudState final
{
    /** The rover's speed, in kilometers per hour */
    float SpeedKilometersPerHour = 0.0f;

    /** How far the rover is from the base at the world's origin, in meters */
    float BaseDistanceMeters = 0.0f;

    /** Where the camera looks */
    float Heading = 0.0f;

    /** Where the base is, seen from the rover */
    float BaseBearing = 0.0f;

    /** Where the nearest delivery bay is, seen from the rover; unset without one */
    TOptional<float> BayBearing;

    /** Where the nearest delivery bay shows on the picture, in points; unset when it is behind the camera */
    TOptional<FVector2> BayOnScreen;

    /** How far the nearest delivery bay is, in meters */
    float BayDistanceMeters = 0.0f;

    /** Pieces of cargo delivered */
    int32 Delivered = 0;

    /** Pieces of cargo in all */
    int32 CargoCount = 0;

    /** Seconds the delivery job has taken so far, or took */
    float ElapsedTime = 0.0f;

    /** True once every piece of cargo is delivered */
    bool bComplete = false;

    /** True for a moment after a piece of cargo was delivered */
    bool bJustDelivered = false;

    /** True while the controls are shown */
    bool bShowHints = false;

    /** True while photo mode flies the camera, and the HUD hides */
    bool bPhotoMode = false;

    /** True while the autopilot drives */
    bool bAutopilot = false;
};
