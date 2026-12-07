#pragma once

#include "CoreMinimal.h"
#include "Look/Data/FMoonMinerLookState.h"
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
    /** A look that follows Look */
    explicit MMoonMinerLook(FMoonMinerLookState& InLook);

    /** Moves the camera, shows the ship, shrinks the crystals and plays the juice, after each step of the rules */
    void OnFixedUpdate(MWorld& World, float) override;

private:
    /** Moves the camera to the ship, or to the base, and widens its view with the ship's speed */
    void MoveCamera(const struct FScenePlane& Plane, const struct FShip& Ship);

    /** Shrinks each rock's crystal as the rock runs out of ore, and keeps it upright while the rock spins */
    void ShapeCrystals(const struct FScenePlane& Plane);

    /** Draws how far the laser reaches from the ship, and a line to the rock it would mine */
    void DrawMiningRange(class MDebugDraw& Debug, const struct FScenePlane& Plane, const struct FShip& Ship) const;

    /** Starts the tweens of a bank and a hit, when the run had one since the last step */
    void PlayJuice(class MTweens& Tweens, const struct FMiningRunState& RunState);

private: // Variables
    /** What the look follows */
    FMoonMinerLookState& Look;
};
