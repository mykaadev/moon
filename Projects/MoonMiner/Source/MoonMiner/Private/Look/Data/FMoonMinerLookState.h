#pragma once

#include "CoreMinimal.h"
#include "Math/FCurve.h"
#include "Tweens/TweensTypes.h"
#include "World/MEntity.h"

// What the look of the world depends on. The game writes it; the look subsystem reads it
struct FMoonMinerLookState final
{
    /** The run whose entities the look follows */
    const class MMiningRun* Run = nullptr;

    /** The camera's entity */
    MEntity Camera{};

    /** The ship's look, a child of the ship that holds its sprite and its flames */
    MEntity ShipLook{};

    /** True while the camera follows the ship; false keeps it on the base */
    bool bFollowShip = false;

    /** True while the ship shows */
    bool bShowShip = false;

    /** How much of the world fits on the short side of the screen, in centimeters */
    float ViewSize = 3200.0f;

    /** The view size times this, by the ship's speed, while the camera follows the ship */
    FCurve SpeedZoom{};

    /** True when the camera must jump to its place instead of gliding there */
    bool bCameraJump = true;

    /** The banked ore the look last saw, to notice a bank */
    int32 SeenBankedOre = 0;

    /** The hit flash the look last saw, to notice a hit */
    float SeenHitFlash = 0.0f;

    /** The base's pulse when ore is banked */
    FTweenHandle BasePulse{};

    /** The base's size at rest */
    FVector2 BaseRestSize{};
};
