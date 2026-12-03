#pragma once

#include "CoreMinimal.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"
#include "Run/Components/MiningComponents.h"
#include "Run/RunTypes.h"

// One run of Moon Miner on a world, as a subsystem of the world: it makes the ship, the rocks,
// the debris and the base, holds the clock, the oxygen and the ore, and ends the run. The
// entities' behaviors steer them and mine; the 2D physics moves them. A run lies flat on the
// world's XY plane, seen from above; its 2D positions have X to the right and Y up
//
//     MMiningRun& Run = MMiningRun::AddSubsystems(World);
//     Run.Reset(Seed);
class MMiningRun final : public MSubsystem
{
public: // Functions
    /** A run on World, with no entities until Reset */
    explicit MMiningRun(MWorld& InWorld);

    /** Adds the run to World, and the 2D physics when World has none; returns the run */
    static MMiningRun& AddSubsystems(MWorld& World);

    /** Counts the clocks down, uses oxygen outside the base, counts the time, and ends the run */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Starts a new run, replacing the entities of the last one. The same Seed gives the same field of rocks and debris */
    void Reset(uint64 Seed);

    /** Gives the ship Controls for the next steps, instead of the player's */
    void SetControls(const FShipControls& Controls);

    /** Lets the ship read the player's controls, or holds it still */
    void SetPlayerControlled(bool bPlayer);

    /** True while the run goes on */
    [[nodiscard]] bool IsActive() const { return State.End == ERunEnd::None; }

    /** The ship, as its entity holds it now */
    [[nodiscard]] FShip GetShip() const;

    /** The rocks that still hold ore, in the order the rules handle them */
    [[nodiscard]] TArray<FOreRock> GetRocks() const;

    /** The debris pieces */
    [[nodiscard]] TArray<FDebris> GetDebris() const;

    /** The run's state */
    [[nodiscard]] const FMiningRunState& GetState() const { return State; }

    /** The base's entity */
    [[nodiscard]] MEntity GetBase() const { return State.Base; }

    /** The rock that the laser is mining, or nothing */
    [[nodiscard]] TOptional<FOreRock> GetMiningTarget() const;

    /** The entity of the rock that the laser is mining, or an invalid one */
    [[nodiscard]] MEntity GetMiningRock() const;

    /** The rock that the laser would mine, or nothing */
    [[nodiscard]] TOptional<FOreRock> GetRockInRange() const;

    /** The entity of the rock that the laser would mine: the nearest within range, the later one of two equally near; or an invalid one */
    [[nodiscard]] MEntity FindRockInRange() const;

    /** Oxygen left, from 0 to MaxOxygen */
    [[nodiscard]] float GetOxygen() const { return State.Oxygen; }

    /** Seconds left in the run */
    [[nodiscard]] float GetTimeLeft() const { return State.TimeLeft; }

    /** Ore in the ship, not banked yet */
    [[nodiscard]] int32 GetCarriedOre() const { return State.CarriedOre; }

    /** Ore brought to the base */
    [[nodiscard]] int32 GetBankedOre() const { return State.BankedOre; }

    /** The score: banked ore times ScorePerOre */
    [[nodiscard]] int32 GetScore() const { return State.BankedOre * ScorePerOre; }

    /** True while the ship is inside the base ring */
    [[nodiscard]] bool IsShipInBase() const;

    /** Why the run ended, or ERunEnd::None while it goes on */
    [[nodiscard]] ERunEnd GetEnd() const { return State.End; }

    /** Seconds left of the red flash after a debris hit */
    [[nodiscard]] float GetHitFlashTime() const { return State.HitFlashTime; }

    /** Seconds left of the banked-ore message */
    [[nodiscard]] float GetBankFlashTime() const { return State.BankFlashTime; }

    /** Ore in the last banking */
    [[nodiscard]] int32 GetLastBankedOre() const { return State.LastBankedOre; }

    /** Puts Ore mined from a rock into the ship */
    void AddCarriedOre(int32 Ore) { State.CarriedOre += Ore; }

    /** Takes a rock that ran out of ore out of the run, and destroys it */
    void RemoveRock(MEntity Rock);

    /** Lets Piece hit the ship, when the hit cooldown allows: it costs oxygen and pushes the two apart */
    void HitShip(MEntity Piece);

    /** Refills oxygen for DeltaTime seconds, and banks the ore in the ship */
    void RefillAndBank(float DeltaTime);

public: // Variables
    /** Half the width and height of the square world, in centimeters */
    static constexpr float WorldHalfSize = 4000.0f;

    /** Radius of the base ring, in centimeters. Inside it, oxygen refills and ore is banked */
    static constexpr float BaseRadius = 350.0f;

    /** Collision radius of the ship, in centimeters */
    static constexpr float ShipRadius = 45.0f;

    /** Collision radius of a debris piece, in centimeters */
    static constexpr float DebrisRadius = 22.0f;

    /** How far the ship's center can be from a rock's edge to mine it, in centimeters */
    static constexpr float MiningRange = 160.0f;

    /** Oxygen at the start of a run */
    static constexpr float MaxOxygen = 100.0f;

    /** Length of a run, in seconds */
    static constexpr float RunLength = 180.0f;

    /** Score for each banked ore */
    static constexpr int32 ScorePerOre = 10;

    /** Seconds that the red flash lasts after a debris hit */
    static constexpr float HitFlashLength = 0.4f;

    /** Forward acceleration while thrusting, in centimeters per second squared */
    static constexpr float ShipThrust = 900.0f;

    /** Deceleration while braking, in centimeters per second squared */
    static constexpr float ShipBrake = 1200.0f;

    /** Turn rate, in degrees per second */
    static constexpr float ShipTurnRateDegrees = 220.0f;

    /** Share of the speed lost each second when the engine is off, as an exponential rate per second */
    static constexpr float ShipDrag = 0.6f;

    /** Top speed, in centimeters per second */
    static constexpr float ShipTopSpeed = 900.0f;

    /** Share of the speed that the ship keeps when it bounces off a rock or the world edge */
    static constexpr float ShipBounce = 0.4f;

    /** Seconds to take one ore */
    static constexpr float MiningInterval = 0.35f;

    /** Oxygen used each second */
    static constexpr float OxygenUse = 2.5f;

    /** Extra oxygen used each second while thrusting */
    static constexpr float ThrustOxygenUse = 1.5f;

    /** Oxygen gained each second inside the base */
    static constexpr float OxygenRefill = 30.0f;

    /** Oxygen lost when debris hits the ship */
    static constexpr float DebrisHitOxygen = 12.0f;

    /** Speed added to the ship, away from the debris, when debris hits it, in centimeters per second */
    static constexpr float DebrisPush = 450.0f;

    /** Seconds after a debris hit during which debris cannot hit again */
    static constexpr float HitCooldown = 1.0f;

    /** Seconds that the message lasts after ore is banked */
    static constexpr float BankFlashLength = 2.0f;

    /** Number of rocks at the start of a run */
    static constexpr int32 RockCount = 40;

    /** Number of debris pieces */
    static constexpr int32 DebrisCount = 10;

    /** Rocks start at least this far from the base, in centimeters */
    static constexpr float RockClearRadius = 900.0f;

    /** Smallest gap between two rocks at the start, in centimeters */
    static constexpr float RockSpacing = 120.0f;

    /** Fastest rock drift, in centimeters per second */
    static constexpr float RockMaxDrift = 25.0f;

    /** Slowest debris speed, in centimeters per second */
    static constexpr float DebrisMinSpeed = 300.0f;

    /** Fastest debris speed, in centimeters per second */
    static constexpr float DebrisMaxSpeed = 550.0f;

private: // Variables
    /** The world the run lives in */
    MWorld& World;

    /** The state of the current run */
    FMiningRunState State;
};
