#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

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
    Count, // The number of sizes, not a size
};

// What each rock of one size starts with, as its prefab says
struct FRockSize final
{
    /** Collision radius, in centimeters */
    float Radius = 0.0f;

    /** Ore of a rock of this size nearest the base */
    int32 BaseOre = 0;
};

// The radius and ore of each rock size, smallest first
using FRockSizes = TStaticArray<FRockSize, static_cast<int32>(ERockSize::Count)>;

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

// The state of a run: the clock, the oxygen, the ore, and the ship, rocks and debris in a
// fixed order, so every step handles them in the same order
struct FMiningRunState final
{
    /** The random numbers of the run */
    MRandomStream Random{0};

    /** The ship's entity */
    MEntity Ship{};

    /** The base's entity */
    MEntity Base{};

    /** The rocks that still hold ore, in the order the rules handle them */
    TArray<MEntity> Rocks{};

    /** The debris pieces, in the order the rules handle them */
    TArray<MEntity> Debris{};

    /** The four walls at the world's edge, which the ship bounces off */
    TArray<MEntity> Walls{};

    /** Oxygen left */
    float Oxygen = 100.0f;

    /** Seconds left in the run */
    float TimeLeft = 180.0f;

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

    /** Seconds left of the banked-ore message */
    float BankFlashTime = 0.0f;

    /** Ore in the last banking */
    int32 LastBankedOre = 0;
};
