#pragma once

#include "CoreMinimal.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"

// What the player asks of the ship during one step
struct FShipControls final
{
    /** Turn direction: 1 turns left (counterclockwise), -1 turns right, 0 holds the course */
    MPROPERTY(VisibleAnywhere)
    float Turn = 0.0f;

    /** True while the engine pushes the ship forward */
    MPROPERTY(VisibleAnywhere)
    bool bThrust = false;

    /** True while the ship slows down */
    MPROPERTY(VisibleAnywhere)
    bool bBrake = false;

    /** True while the mining laser is on */
    MPROPERTY(VisibleAnywhere)
    bool bMine = false;
};

// The player's ship as the run reads it from its entity: where it is, how it moves, and
// whether its engine fires
struct FShip final
{
    /** Center, in centimeters */
    FVector2 Position;

    /** Center at the previous step, for smooth drawing between steps */
    FVector2 PreviousPosition;

    /** Velocity, in centimeters per second */
    FVector2 Velocity;

    /** Facing, in radians, counterclockwise from +X */
    float Angle = 0.0f;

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

// A moon rock that holds ore, as the run makes it and as it reads it from its entity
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

    /** Rotation speed, in radians per second */
    float SpinRate = 0.0f;

    /** How big the rock is, which picks its radius, ore and sprite */
    ERockSize Size = ERockSize::Small;

    /** Collision radius, in centimeters */
    float Radius = 0.0f;

    /** Ore left in the rock */
    int32 Ore = 0;

    /** Ore the rock started with */
    int32 StartOre = 0;
};

// A piece of debris that crosses the field, as the run makes it and as it reads it from its entity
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

// The ship of a run, on its entity: whether its engine fires, and the controls for the next
// step. Where it is and how it moves are its transform and its Body 2D
struct FShipComponent final
{
    /** True while the engine fires */
    MPROPERTY(VisibleAnywhere)
    bool bThrusting = false;

    /** What the player or the autopilot asks for; the game writes it before each step */
    MPROPERTY(VisibleAnywhere)
    FShipControls Controls{};
};

// A rock of a run, on its entity: its size and its ore. Where it is and how it drifts are
// its transform and its Body 2D
struct FRockComponent final
{
    /** How big the rock is; the run picks it when the rock is made, with its radius, ore and sprite */
    MPROPERTY(VisibleAnywhere, Category("Ore"))
    ERockSize Size = ERockSize::Small;

    /** Collision radius, in centimeters */
    MPROPERTY(VisibleAnywhere, Category("Ore"))
    float Radius = 0.0f;

    /** Ore left in the rock */
    MPROPERTY(EditAnywhere, Category("Ore"), ClampMin(0.0f))
    int32 Ore = 0;

    /** Ore the rock started with */
    int32 StartOre = 0;
};

// Marks a piece of debris of a run. Where it is and how it moves are its transform and its
// Body 2D; its collider is a sensor, which notices the ship when they touch
struct FDebrisComponent final
{
};

// How the game frames the moon, on one entity of the startup scene: the camera that follows
// the ship, and how much of the moon the shorter side of the window shows, in centimeters
struct MSTRUCT(DisplayName("Moon Miner View")) FMoonMinerViewComponent final
{
    /** The camera that the game moves */
    MPROPERTY(EditAnywhere, Tooltip("The camera that follows the ship during a run"))
    FEntityRef Camera{};

    /** The moon shown during a run */
    MPROPERTY(EditAnywhere, Category("Framing"), ClampMin(500.0f), ClampMax(6000.0f), Tooltip("Centimeters of moon across the shorter side of the window, while flying"))
    float FlyingViewSize = 1500.0f;

    /** The moon shown on the title screen */
    MPROPERTY(EditAnywhere, Category("Framing"), ClampMin(500.0f), ClampMax(6000.0f), Tooltip("Centimeters of moon across the shorter side of the window, on the title screen"))
    float TitleViewSize = 3200.0f;
};

// The state of a run, on the run's entity: the clock, the oxygen, the ore, and the ship,
// rocks and debris in a fixed order, so every step handles them in the same order
struct FMiningRunComponent final
{
    /** The random numbers of the run */
    MRandomStream Random{0};

    /** The ship's entity */
    FEntity Ship{};

    /** The rocks that still hold ore, in the order the rules handle them */
    TArray<FEntity> Rocks{};

    /** The debris pieces, in the order the rules handle them */
    TArray<FEntity> Debris{};

    /** The four walls at the world's edge, which the ship bounces off */
    TArray<FEntity> Walls{};

    /** The rock that the laser mines, or an invalid entity */
    FEntity MiningRock{};

    /** Time spent on the current ore, in seconds */
    MPROPERTY(VisibleAnywhere)
    float MiningTimer = 0.0f;

    /** Oxygen left */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(100.0f))
    float Oxygen = 100.0f;

    /** Seconds left in the run */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float TimeLeft = 180.0f;

    /** Ore in the ship */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    int32 CarriedOre = 0;

    /** Ore brought to the base */
    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    int32 BankedOre = 0;

    /** Why the run ended */
    ERunEnd End = ERunEnd::None;

    /** Seconds before debris can hit the ship again */
    MPROPERTY(VisibleAnywhere)
    float HitCooldownLeft = 0.0f;

    /** Seconds left of the red flash */
    MPROPERTY(VisibleAnywhere)
    float HitFlashTime = 0.0f;

    /** Seconds left of the banked-ore message */
    float BankFlashTime = 0.0f;

    /** Ore in the last banking */
    int32 LastBankedOre = 0;
};

// One run of Moon Miner on a world: the ship, the rocks and the debris are entities with 2D
// physics bodies, the rules are behaviours, and this class starts runs and reads their state.
// The physics moves the bodies and bounces the ship off rocks and walls; the rules steer them
// by their velocities. It knows nothing about keys or drawing; the game turns actions into
// FShipControls and draws the state. A run lies flat on the world's XY plane, seen from above;
// its 2D positions have X to the right and Y up
//
//     MMiningRun::AddBehaviours(World);          // once
//     MMiningRun Run(World);
//     Run.Reset(Seed);
//     Run.SetControls(Controls);              // before each step; the world takes the steps
class MMiningRun final
{
public: // Functions
    /** A run on World, which must have the behaviours of AddBehaviours */
    explicit MMiningRun(MWorld& InWorld);

    /** Adds the behaviours of the rules to World, in the order they run, and the 2D physics when World has none */
    static void AddBehaviours(MWorld& World);

    /** Starts a new run, replacing the entities of the last one. The same Seed gives the same field of rocks and debris */
    void Reset(uint64 Seed);

    /** Sets the controls for the next steps */
    void SetControls(const FShipControls& Controls);

    /** The ship, as its entity holds it now */
    [[nodiscard]] FShip GetShip() const;

    /** The rocks that still hold ore, in the order the rules handle them */
    [[nodiscard]] TArray<FOreRock> GetRocks() const;

    /** The debris pieces */
    [[nodiscard]] TArray<FDebris> GetDebris() const;

    /** The entities of the ship, the rocks, the debris and the base, for the game to dress */
    [[nodiscard]] const FMiningRunComponent& GetState() const;

    /** The base's entity */
    [[nodiscard]] FEntity GetBase() const { return Base; }

    /** The rock that the laser is mining, or nothing */
    [[nodiscard]] TOptional<FOreRock> GetMiningTarget() const;

    /** The rock that the laser would mine, or nothing */
    [[nodiscard]] TOptional<FOreRock> GetRockInRange() const;

    /** Oxygen left, from 0 to MaxOxygen */
    [[nodiscard]] float GetOxygen() const { return GetState().Oxygen; }

    /** Seconds left in the run */
    [[nodiscard]] float GetTimeLeft() const { return GetState().TimeLeft; }

    /** Ore in the ship, not banked yet */
    [[nodiscard]] int32 GetCarriedOre() const { return GetState().CarriedOre; }

    /** Ore brought to the base */
    [[nodiscard]] int32 GetBankedOre() const { return GetState().BankedOre; }

    /** The score: banked ore times ScorePerOre */
    [[nodiscard]] int32 GetScore() const { return GetState().BankedOre * ScorePerOre; }

    /** True while the ship is inside the base ring */
    [[nodiscard]] bool IsShipInBase() const;

    /** Why the run ended, or ERunEnd::None while it goes on */
    [[nodiscard]] ERunEnd GetEnd() const { return GetState().End; }

    /** Seconds left of the red flash after a debris hit */
    [[nodiscard]] float GetHitFlashTime() const { return GetState().HitFlashTime; }

    /** Seconds left of the banked-ore message */
    [[nodiscard]] float GetBankFlashTime() const { return GetState().BankFlashTime; }

    /** Ore in the last banking */
    [[nodiscard]] int32 GetLastBankedOre() const { return GetState().LastBankedOre; }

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

    /** The run's entity, with its FMiningRunComponent */
    FEntity RunEntity;

    /** The base's entity */
    FEntity Base;
};
