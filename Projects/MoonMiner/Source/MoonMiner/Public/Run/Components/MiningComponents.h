#pragma once

#include "Assets/FAssetId.h"
#include "Audio/MSound.h"
#include "CoreMinimal.h"
#include "Rendering/MFont.h"
#include "Rendering/MTexture.h"
#include "Math/FCurve.h"
#include "World/FEntityRef.h"
#include "World/MWorld.h"
#include "Run/RunTypes.h"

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

    /** The input actions that the game reads */
    MPROPERTY(EditAnywhere, AssetType("InputActions"), Category("Assets"))
    FAssetId InputActions{};

    /** The HUD over a run */
    MPROPERTY(EditAnywhere, AssetType("Widget"), Category("Assets"))
    FAssetId HudScreen{};

    /** The title screen */
    MPROPERTY(EditAnywhere, AssetType("Widget"), Category("Assets"))
    FAssetId TitleScreen{};

    /** The game-over screen */
    MPROPERTY(EditAnywhere, AssetType("Widget"), Category("Assets"))
    FAssetId GameOverScreen{};

    /** The font of the HUD's text */
    MPROPERTY(EditAnywhere, Category("Assets"))
    TAssetRef<MFont> Font{};

    /** The arrow that points home, pointing right */
    MPROPERTY(EditAnywhere, Category("Assets"))
    TAssetRef<MTexture> Arrow{};

    /** Plays when a run starts */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    TAssetRef<MSound> StartSound{};

    /** Plays when a run ends */
    MPROPERTY(EditAnywhere, Category("Sounds"))
    TAssetRef<MSound> OverSound{};
};

// The prefabs that a run makes its entities from, in the scene's World Settings
struct MSTRUCT(DisplayName("Mining Run")) FMiningRunSettings final
{
    /** The ship */
    MPROPERTY(EditAnywhere, AssetType("Prefab"))
    FAssetId Ship{};

    /** A small rock */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Rocks"))
    FAssetId SmallRock{};

    /** A medium rock */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Rocks"))
    FAssetId MediumRock{};

    /** A large rock */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Rocks"))
    FAssetId LargeRock{};

    /** A piece of debris */
    MPROPERTY(EditAnywhere, AssetType("Prefab"))
    FAssetId Debris{};

    /** The base */
    MPROPERTY(EditAnywhere, AssetType("Prefab"))
    FAssetId Base{};
};
