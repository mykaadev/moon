#pragma once

#include "CoreMinimal.h"
#include "Math/FCurve.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"
#include "Run/RunTypes.h"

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

    /** How much more of the moon shows as the ship speeds up: the flying view size times this, by the ship's speed */
    MPROPERTY(EditAnywhere, Category("Framing"), Tooltip("The flying view size times this, by the ship's speed in cm/s: the view widens as the ship goes faster"))
    FCurve SpeedZoom = FCurve::MakeLine(0.0f, 1.0f, 900.0f, 1.3f);
};

// The state of a run, on the run's entity: the clock, the oxygen, the ore, and the ship,
// rocks and debris in a fixed order, so every step handles them in the same order
struct FMiningRunComponent final
{
    /** The random numbers of the run */
    MRandomStream Random{0};

    /** The ship's entity */
    MEntity Ship{};

    /** The rocks that still hold ore, in the order the rules handle them */
    TArray<MEntity> Rocks{};

    /** The debris pieces, in the order the rules handle them */
    TArray<MEntity> Debris{};

    /** The four walls at the world's edge, which the ship bounces off */
    TArray<MEntity> Walls{};

    /** The rock that the laser mines, or an invalid entity */
    MEntity MiningRock{};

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
