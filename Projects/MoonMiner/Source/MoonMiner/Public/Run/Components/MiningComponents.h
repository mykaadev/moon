#pragma once

#include "Assets/FAssetId.h"
#include "Audio/FSoundCue.h"
#include "CoreMinimal.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "Input/FInputAssetTypes.h"
#include "Math/FCurve.h"
#include "Rendering/MTexture.h"
#include "World/FEntityRef.h"
#include "World/FWorldAssetTypes.h"

// How the game frames the moon, on one entity of the startup scene: the camera that follows
// the ship, and how much of the moon the shorter side of the window shows, in centimeters
struct MSTRUCT(DisplayName("Moon Miner View")) FMoonMinerViewComponent final
{
    /** The camera that the game moves */
    MPROPERTY(EditAnywhere, Tooltip("The camera that follows the ship during a run"))
    FEntityRef Camera{};

    /** The moon shown during a run */
    MPROPERTY(EditAnywhere, Category("Framing"), ClampMin(500.0f), ClampMax(6000.0f),
        Tooltip("Centimeters of moon across the shorter side of the window, while flying"))
    float FlyingViewSize = 1500.0f;

    /** The moon shown on the title screen */
    MPROPERTY(EditAnywhere, Category("Framing"), ClampMin(500.0f), ClampMax(6000.0f),
        Tooltip("Centimeters of moon across the shorter side of the window, on the title screen"))
    float TitleViewSize = 3200.0f;

    /** How much more of the moon shows as the ship speeds up: the flying view size times this, by the ship's speed */
    MPROPERTY(EditAnywhere, Category("Framing"),
        Tooltip("The flying view size times this, by the ship's speed in cm/s: the view widens as the ship goes faster"))
    FCurve SpeedZoom = FCurve::MakeLine(0.0f, 1.0f, 900.0f, 1.3f);

    /** The input actions that the game reads */
    MPROPERTY(EditAnywhere, AssetType(FInputAssetTypes::InputActions), Category("Assets"))
    FAssetId InputActions{};

    /** The HUD over a run */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget), Category("Assets"))
    FAssetId HudScreen{};

    /** The title screen */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget), Category("Assets"))
    FAssetId TitleScreen{};

    /** The game-over screen */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Widget), Category("Assets"))
    FAssetId GameOverScreen{};

    /** The arrow that points home, pointing right */
    MPROPERTY(EditAnywhere, Category("Assets"))
    TAssetRef<MTexture> Arrow{};

    /** Plays when a run starts */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    FSoundCue StartSound{.Volume = 0.6f};

    /** Plays when a run ends */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    FSoundCue OverSound{.Volume = 0.6f};
};

// How a run plays: the prefabs it makes its entities from, its rules' numbers, and cheats
struct MSTRUCT(DisplayName("Mining Run")) FMiningRunSettings final
{
    /** The ship */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Ship{};

    /** A small rock */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab), Category("Rocks"))
    FAssetId SmallRock{};

    /** A medium rock */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab), Category("Rocks"))
    FAssetId MediumRock{};

    /** A large rock */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab), Category("Rocks"))
    FAssetId LargeRock{};

    /** A piece of debris */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Debris{};

    /** The base */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Base{};

    /** Half the width and height of the square world, in centimeters */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(1000.0f))
    float WorldHalfSize = 4000.0f;

    /** Rocks at the start of a run */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(0.0f))
    int32 RockCount = 40;

    /** Debris pieces */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(0.0f))
    int32 DebrisCount = 10;

    /** Rocks start at least this far from the base, in centimeters */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(0.0f))
    float RockClearRadius = 900.0f;

    /** Gap kept between rocks at the start, in centimeters */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(0.0f))
    float RockSpacing = 120.0f;

    /** Fastest drift of a rock, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(0.0f))
    float RockMaxDrift = 25.0f;

    /** Slowest debris, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(0.0f))
    float DebrisMinSpeed = 300.0f;

    /** Fastest debris, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Field"), ClampMin(0.0f))
    float DebrisMaxSpeed = 550.0f;

    /** Radius of the base ring, inside which oxygen refills and ore is banked, in centimeters */
    MPROPERTY(EditAnywhere, Category("Base"), ClampMin(50.0f))
    float BaseRadius = 350.0f;

    /** How far the ship's center can be from a rock's edge to mine it, in centimeters */
    MPROPERTY(EditAnywhere, Category("Mining"), ClampMin(0.0f))
    float MiningRange = 160.0f;

    /** Score for each banked ore */
    MPROPERTY(EditAnywhere, Category("Mining"), ClampMin(0.0f))
    int32 ScorePerOre = 10;

    /** Oxygen at the start of a run */
    MPROPERTY(EditAnywhere, Category("Oxygen"), ClampMin(1.0f))
    float MaxOxygen = 100.0f;

    /** Oxygen used each second outside the base */
    MPROPERTY(EditAnywhere, Category("Oxygen"), ClampMin(0.0f))
    float OxygenUse = 2.5f;

    /** Extra oxygen used each second while thrusting */
    MPROPERTY(EditAnywhere, Category("Oxygen"), ClampMin(0.0f))
    float ThrustOxygenUse = 1.5f;

    /** Oxygen gained each second inside the base */
    MPROPERTY(EditAnywhere, Category("Oxygen"), ClampMin(0.0f))
    float OxygenRefill = 30.0f;

    /** Length of a run, in seconds */
    MPROPERTY(EditAnywhere, Category("Oxygen"), ClampMin(1.0f))
    float RunLength = 180.0f;

    /** Oxygen lost when debris hits the ship */
    MPROPERTY(EditAnywhere, Category("Hits"), ClampMin(0.0f))
    float DebrisHitOxygen = 12.0f;

    /** Speed added to the ship, away from the debris, when debris hits it, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Hits"), ClampMin(0.0f))
    float DebrisPush = 450.0f;

    /** Seconds after a hit during which debris cannot hit again */
    MPROPERTY(EditAnywhere, Category("Hits"), ClampMin(0.0f))
    float HitCooldown = 1.0f;

    /** Seconds that the red flash lasts after a hit */
    MPROPERTY(EditAnywhere, Category("Hits"), ClampMin(0.05f))
    float HitFlashLength = 0.4f;

    /** Seconds that the message lasts after ore is banked */
    MPROPERTY(EditAnywhere, Category("Mining"), ClampMin(0.0f))
    float BankFlashLength = 2.0f;

    /** The ship never runs out of oxygen; never saved */
    MPROPERTY(EditAnywhere, Transient, Category("Cheats"))
    bool bInfiniteOxygen = false;

    /** Debris pass through the ship; never saved */
    MPROPERTY(EditAnywhere, Transient, Category("Cheats"))
    bool bNoDebrisHits = false;
};
