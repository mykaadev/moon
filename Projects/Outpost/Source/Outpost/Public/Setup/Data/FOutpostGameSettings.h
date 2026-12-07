#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// How Outpost sets up a scene to play: the prefabs it places, the player's actions and HUD, and
// the numbers of the stress test. The project's game settings file holds it, and Project
// Settings edits it:
//
//     const TResult<FOutpostGameSettings> Settings = Application.ReadGameSettings<FOutpostGameSettings>();
struct MSTRUCT(DisplayName("Outpost Game Settings")) FOutpostGameSettings final
{
    /** The rover the player drives */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"))
    FAssetId Rover{};

    /** The camera that follows the rover, and flies in photo mode */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"))
    FAssetId ChaseCamera{};

    /** The crate that -Crates drops */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"))
    FAssetId Crate{};

    /** The player's actions */
    MPROPERTY(EditAnywhere, AssetType("InputActions"), Category("Assets"))
    FAssetId InputActions{};

    /** The HUD while driving */
    MPROPERTY(EditAnywhere, AssetType("Widget"), Category("Assets"))
    FAssetId Hud{};

    /** The name of the scene entity where the rover starts; without one it starts at Fallback Start */
    MPROPERTY(EditAnywhere, Category("Scene"))
    FString PlayerStartName = "Player Start";

    /** Where the rover starts when the scene has no player start, in centimeters */
    MPROPERTY(EditAnywhere, Category("Scene"), Units("cm"),
        Tooltip("Used only when the scene has no entity named Player Start Name"))
    FVector FallbackStart{};

    /** Which way the rover faces at Fallback Start, in degrees from +X toward +Y */
    MPROPERTY(EditAnywhere, Category("Scene"), Units("\xC2\xB0"))
    float FallbackYaw = 0.0f;

    /** How far above the start the rover is placed, so it drops onto its wheels, in centimeters */
    MPROPERTY(EditAnywhere, Category("Scene"), ClampMin(0.0f), Units("cm"))
    float StartLift = 40.0f;

    /** The ground point that -Crates drops its crates above, in centimeters */
    MPROPERTY(EditAnywhere, Category("Stress Test"), Units("cm"))
    FVector CrateDropCenter{900.0f, 4000.0f, 0.0f};

    /** The gap between the centers of dropped crates, in centimeters */
    MPROPERTY(EditAnywhere, Category("Stress Test"), ClampMin(100.0f), Units("cm"))
    float CrateDropSpacing = 150.0f;

    /** Dropped crates in each row and in each column of a layer */
    MPROPERTY(EditAnywhere, Category("Stress Test"), ClampMin(1.0f))
    int32 CratesPerRow = 12;

    /** The most crates -Crates drops */
    MPROPERTY(EditAnywhere, Category("Stress Test"), ClampMin(0.0f))
    int32 MaxCrates = 20000;

    /** Seconds the controls stay on the screen after the start */
    MPROPERTY(EditAnywhere, Category("HUD"), ClampMin(0.0f), Units("s"))
    float HintTime = 20.0f;

    /** Seconds the message of a delivery stays */
    MPROPERTY(EditAnywhere, Category("HUD"), ClampMin(0.0f), Units("s"))
    float DeliveryMessageTime = 3.0f;
};
