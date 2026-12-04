#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// How Outpost sets up a scene to play: the prefabs it places and reads, the player's actions and
// HUD, and the numbers of the stress test. It sits on the root of the game's setup prefab: the
// one prefab of the project whose root has it
struct MSTRUCT(DisplayName("Outpost Game")) FOutpostGameComponent final
{
    /** The rover the player drives */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"))
    FAssetId Rover{};

    /** The camera that follows the rover, and flies in photo mode */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"))
    FAssetId ChaseCamera{};

    /** The props' physics: each child shows a mesh, and every entity of the scene that shows it gets the child's body, collider, cargo and the parts under it */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"), Tooltip("Each child names a mesh by showing it; scene entities that show that mesh get the child's Body 3D, Collider 3D, Cargo and children"))
    FAssetId PropPhysics{};

    /** The crate that -Crates drops */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"))
    FAssetId Crate{};

    /** The route that -Autopilot and -Benchmark drive: the root's children, in the order of their names */
    MPROPERTY(EditAnywhere, AssetType("Prefab"), Category("Prefabs"), Tooltip("The children of the root are the waypoints, driven in the order of their names"))
    FAssetId AutopilotRoute{};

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
    MPROPERTY(EditAnywhere, Category("Scene"), Tooltip("Used only when the scene has no entity named Player Start Name"))
    FVector FallbackStart{};

    /** Which way the rover faces at Fallback Start, in degrees from +X toward +Y */
    MPROPERTY(EditAnywhere, Category("Scene"))
    float FallbackYaw = 0.0f;

    /** How far above the start the rover is placed, so it drops onto its wheels, in centimeters */
    MPROPERTY(EditAnywhere, Category("Scene"), ClampMin(0.0f))
    float StartLift = 40.0f;

    /** The gravity a scene gets when its World Settings have no Physics 3D, in cm/s²: the Moon's */
    MPROPERTY(EditAnywhere, Category("Scene"), Tooltip("Used only when the scene's World Settings have no Physics 3D; in cm/s\xC2\xB2"))
    FVector Gravity{0.0f, 0.0f, -162.0f};

    /** The ground point that -Crates drops its crates above, in centimeters */
    MPROPERTY(EditAnywhere, Category("Stress Test"))
    FVector CrateDropCenter{0.0f, -3600.0f, 0.0f};

    /** The gap between the centers of dropped crates, in centimeters */
    MPROPERTY(EditAnywhere, Category("Stress Test"), ClampMin(100.0f))
    float CrateDropSpacing = 150.0f;

    /** Dropped crates in each row and in each column of a layer */
    MPROPERTY(EditAnywhere, Category("Stress Test"), ClampMin(1.0f))
    int32 CratesPerRow = 12;

    /** The most crates -Crates drops */
    MPROPERTY(EditAnywhere, Category("Stress Test"), ClampMin(0.0f))
    int32 MaxCrates = 20000;

    /** Seconds the controls stay on the screen after the start */
    MPROPERTY(EditAnywhere, Category("HUD"), ClampMin(0.0f))
    float HintTime = 20.0f;

    /** Seconds the message of a delivery stays */
    MPROPERTY(EditAnywhere, Category("HUD"), ClampMin(0.0f))
    float DeliveryMessageTime = 3.0f;
};
