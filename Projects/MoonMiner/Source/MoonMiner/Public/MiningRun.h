#pragma once

#include "CoreMinimal.h"

// What the player asks of the ship during one step
struct FShipControls final
{
    /** Turn direction: 1 turns left (counterclockwise), -1 turns right, 0 holds the course */
    float Turn = 0.0f;

    /** True while the engine pushes the ship forward */
    bool bThrust = false;

    /** True while the ship slows down */
    bool bBrake = false;

    /** True while the mining laser is on */
    bool bMine = false;
};

// The player's ship
struct FShip final
{
    /** Center, in centimeters */
    FVector2 Position;

    /** Center at the previous step, for smooth drawing between steps */
    FVector2 PreviousPosition;

    /** Velocity, in centimeters per second */
    FVector2 Velocity;

    /** Facing, in radians, counterclockwise from +X. It is never wrapped, so that it blends smoothly */
    float Angle = 0.0f;

    /** Facing at the previous step */
    float PreviousAngle = 0.0f;

    /** True while the engine fires */
    bool bThrusting = false;
};

// How big a rock is
enum class ERockSize : uint8
{
    Small,
    Medium,
    Large,
};

// A moon rock that holds ore
struct FOreRock final
{
    /** Center, in centimeters */
    FVector2 Position;

    /** Center at the previous step */
    FVector2 PreviousPosition;

    /** Drift, in centimeters per second */
    FVector2 Velocity;

    /** Rotation, in radians */
    float Angle = 0.0f;

    /** Rotation at the previous step */
    float PreviousAngle = 0.0f;

    /** Rotation speed, in radians per second */
    float SpinRate = 0.0f;

    /** How big the rock is */
    ERockSize Size = ERockSize::Small;

    /** Collision radius, in centimeters */
    float Radius = 0.0f;

    /** Ore left in the rock */
    int32 Ore = 0;

    /** Ore the rock started with */
    int32 StartOre = 0;
};

// A piece of debris that crosses the field
struct FDebris final
{
    /** Center, in centimeters */
    FVector2 Position;

    /** Center at the previous step */
    FVector2 PreviousPosition;

    /** Velocity, in centimeters per second */
    FVector2 Velocity;

    /** Rotation, in radians */
    float Angle = 0.0f;

    /** Rotation at the previous step */
    float PreviousAngle = 0.0f;

    /** Rotation speed, in radians per second */
    float SpinRate = 0.0f;
};

// Why a run ended
enum class ERunEnd : uint8
{
    None,        // The run goes on
    OutOfOxygen, // The oxygen reached zero
    OutOfTime,   // The run length is over
};

// One run of Moon Miner: the ship, the rocks, the debris, the oxygen, the time and the ore.
// It knows nothing about keys or drawing; the game turns keys into FShipControls and draws
// the state. The world is a square with the base at its center, Y pointing up
//
//     FMiningRun Run;
//     Run.Reset(Seed);
//     Run.Step(Controls, FixedDeltaTime);   // once per fixed step
class FMiningRun final
{
public: // Functions
    /** Starts a new run. The same Seed gives the same field of rocks and debris */
    void Reset(uint64 Seed);

    /** Advances the run by DeltaTime seconds. Does nothing once the run has ended */
    void Step(const FShipControls& Controls, float DeltaTime);

    /** The ship */
    [[nodiscard]] const FShip& GetShip() const { return Ship; }

    /** The rocks that still hold ore */
    [[nodiscard]] const TArray<FOreRock>& GetRocks() const { return Rocks; }

    /** The debris pieces */
    [[nodiscard]] const TArray<FDebris>& GetDebris() const { return Debris; }

    /** The rock that the laser mines in this step, or null */
    [[nodiscard]] const FOreRock* GetMiningTarget() const;

    /** The rock that is close enough to mine, mined or not, or null */
    [[nodiscard]] const FOreRock* GetRockInRange() const;

    /** Oxygen left, from 0 to MaxOxygen */
    [[nodiscard]] float GetOxygen() const { return Oxygen; }

    /** Seconds left in the run */
    [[nodiscard]] float GetTimeLeft() const { return TimeLeft; }

    /** Ore in the ship, not banked yet */
    [[nodiscard]] int32 GetCarriedOre() const { return CarriedOre; }

    /** Ore brought to the base */
    [[nodiscard]] int32 GetBankedOre() const { return BankedOre; }

    /** The score: banked ore times ScorePerOre */
    [[nodiscard]] int32 GetScore() const { return BankedOre * ScorePerOre; }

    /** True while the ship is inside the base ring */
    [[nodiscard]] bool IsShipInBase() const;

    /** Why the run ended, or ERunEnd::None while it goes on */
    [[nodiscard]] ERunEnd GetEnd() const { return End; }

    /** Seconds left of the red flash after a debris hit */
    [[nodiscard]] float GetHitFlashTime() const { return HitFlashTime; }

    /** Seconds left of the message after ore was banked */
    [[nodiscard]] float GetBankFlashTime() const { return BankFlashTime; }

    /** The ore that was banked last */
    [[nodiscard]] int32 GetLastBankedOre() const { return LastBankedOre; }

private:
    /** Turns, thrusts and brakes the ship, and moves it */
    void StepShip(const FShipControls& Controls, float DeltaTime);

    /** Drifts and spins the rocks, and keeps them off the base and inside the world */
    void StepRocks(float DeltaTime);

    /** Moves the debris. Debris that leaves one edge of the world comes back at the other */
    void StepDebris(float DeltaTime);

    /** Pushes the ship out of rocks, and handles debris hits */
    void CollideShip();

    /** Takes ore from the rock in range while the laser is on */
    void StepMining(bool bMining, float DeltaTime);

    /** Uses oxygen, refills it and banks the ore inside the base, and counts down the time */
    void StepOxygenAndTime(float DeltaTime);

    /** Index of the rock that is close enough to mine, or empty */
    [[nodiscard]] TOptional<int32> FindRockInRange() const;

    /** Adds the rocks of a new run */
    void SpawnRocks();

    /** Adds the debris of a new run */
    void SpawnDebris();

    /** A random point in the world at least MinDistance centimeters from the base */
    [[nodiscard]] FVector2 RandomPointAwayFromBase(float MinDistance);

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

private: // Variables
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

    /** The random numbers of the run */
    FRandomStream Random{0};

    /** The ship */
    FShip Ship;

    /** The rocks that still hold ore */
    TArray<FOreRock> Rocks;

    /** The debris pieces */
    TArray<FDebris> Debris;

    /** Index of the rock that the laser mines, or empty */
    TOptional<int32> MiningRockIndex;

    /** Time spent on the current ore, in seconds */
    float MiningTimer = 0.0f;

    /** Oxygen left */
    float Oxygen = MaxOxygen;

    /** Seconds left in the run */
    float TimeLeft = RunLength;

    /** Ore in the ship */
    int32 CarriedOre = 0;

    /** Ore brought to the base */
    int32 BankedOre = 0;

    /** Why the run ended */
    ERunEnd End = ERunEnd::None;

    /** Seconds before debris can hit the ship again */
    float HitCooldownLeft = 0.0f;

    /** Seconds left of the red flash */
    float HitFlashTime = 0.0f;

    /** Seconds left of the bank message */
    float BankFlashTime = 0.0f;

    /** The ore that was banked last */
    int32 LastBankedOre = 0;
};
