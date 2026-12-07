#pragma once

#include "CoreMinimal.h"
#include "Math/FCurve.h"
#include "Tweens/TweensTypes.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Keeps the look of the world in step with the run: the camera follows the ship, the crystals
// shrink as rocks lose ore, the flame burns (a flipbook) while the engine fires, the base turns and pulses
// when ore is banked, and the ship springs back from a hit. The rules never read what it writes
class MMoonMinerLook final : public MSubsystem
{
public: // Variables
    /** The debug drawing category of the mining range */
    static constexpr FStringView MiningRangeCategory = "mining.range";

public: // Functions
    /** Moves the camera, shows the ship, shrinks the crystals and plays the juice, after each step of the rules */
    void OnFixedUpdate(MWorld& World, float) override;

    /** Follows InRun with InCamera, whose view widens by InSpeedZoom with the ship's speed */
    void Follow(const class MMiningRun& InRun, MEntity InCamera, const FCurve& InSpeedZoom);

    /** Shows a screen: while bFlying, the camera follows the ship and the ship shows; InViewSize is the view's size */
    void ShowScreen(bool bFlying, float InViewSize);

    /** Uses InShipLook as the ship's look, shown or hidden as the screen asks */
    void SetShipLook(MEntity InShipLook);

    /** Makes the camera jump to its place on the next step instead of gliding there */
    void JumpCamera();

private:
    /** Moves the camera to the ship, or to the base, and widens its view with the ship's speed */
    void MoveCamera(const struct FScenePlane& Plane, const struct FShip& Ship);

    /** Shows or hides the ship's sprite, as the screen asks */
    void ShowShip();

    /** Shrinks each rock's crystal as the rock runs out of ore, and keeps it upright while the rock spins */
    void ShapeCrystals(const struct FScenePlane& Plane);

    /** Draws how far the laser reaches from the ship, and a line to the rock it would mine */
    void DrawMiningRange(class MDebugDraw& Debug, const struct FScenePlane& Plane, const struct FShip& Ship) const;

    /** Starts the tweens of a bank and a hit, when the run had one since the last step */
    void PlayJuice(class MTweens& Tweens, const struct FMiningRunState& RunState);

    /** Starts the base's pulse, from its size at rest */
    void PulseBase(class MTweens& Tweens);

    /** Squashes the ship's look and lets it spring back */
    void SquashShip(class MTweens& Tweens);

private: // Variables
    /** The run whose entities the look follows */
    const class MMiningRun* Run = nullptr;

    /** The camera's entity */
    MEntity Camera{};

    /** The ship's look, a child of the ship that holds its sprite and its flames */
    MEntity ShipLook{};

    /** The view size times this, by the ship's speed, while the camera follows the ship */
    FCurve SpeedZoom{};

    /** How much of the world fits on the short side of the screen, in centimeters */
    float ViewSize = 3200.0f;

    /** True while the camera follows the ship and the ship shows; false keeps the camera on the base */
    bool bFlying = false;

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
