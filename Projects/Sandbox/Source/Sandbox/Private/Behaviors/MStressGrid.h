#pragma once

#include "Assets/FAssetId.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Behaviors/BehaviorsTypes.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Fills a square grid ahead of its entity with copies of a mesh when its scene starts, as a load
// for the renderer, the shadows and the world. Rows run along X from the entity, centered on it
// across Y; copies can stand in stacks. Each fixed step, some copies can bob up and down, some can
// be taken out and placed again as new entities, and some can change their mesh; point lights can
// hover over some of them. With bodies, the copies fall, stack and bump into each other. All the
// changes follow fixed steps, so a paused game clock pauses them too
class MStressGrid final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnStart() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End MBehavior

    /** The placed copies, in grid order; empty until the grid starts */
    [[nodiscard]] TArrayView<const MEntity> GetCopies() const { return Copies; }

    /** The next copy of Count copies in a fixed order that jumps across the grid; moves Cursor on */
    [[nodiscard]] static int32 NextCopy(int64& Cursor, int32 Count);

    /** True when Index is one of Chosen copies spread evenly over Total copies */
    [[nodiscard]] static bool IsSpread(int32 Index, int32 Chosen, int32 Total);

private:
    /** Places copy Index of the grid */
    [[nodiscard]] MEntity PlaceCopy(int32 Index) const;

    /** Gives Copy, copy Index, the body that Bodies asks for */
    void AddBody(MEntity Copy, int32 Index) const;

    /** Gives the next Swaps copies the next of the grid's meshes */
    void SwapMeshes();

    /** Takes out the next Churn copies and places them again as new entities */
    void ChurnCopies();

    /** Places the point light over copy Index, the Number-th light */
    void PlaceLight(int32 Index, int32 Number) const;

    /** Where copy Index stands, in the world */
    [[nodiscard]] FVector GetCopyLocation(int32 Index) const;

private: // Variables
    /** The mesh of each copy */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh;

    /** The mesh of every other copy; none places Mesh everywhere */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId AlternateMesh;

    /** A mesh spread evenly among the copies, Accents of them */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId AccentMesh;

    /** How many copies show AccentMesh */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Accents = 0;

    /** How many copies to place */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Count = 1000;

    /** The side of the square the copies fill */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Size = 40000.0f;

    /** How many copies stand on top of each other at each place of the grid */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(1000))
    int32 Levels = 1;

    /** How far apart the copies of a stack stand, upward */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float LevelHeight = 100.0f;

    /** The body each copy gets */
    MPROPERTY(EditAnywhere)
    EStressBodies Bodies = EStressBodies::None;

    /** The side of each 2D body's square */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), EditCondition("Bodies == Body2D"))
    float BodySize = 100.0f;

    /** Each body's speed at the start, in a direction that turns from copy to copy */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm/s"), EditCondition("Bodies == Body2D | Body3D"))
    float BodySpeed = 0.0f;

    /** How many copies, spread over the grid, bob a meter up and down, each step */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Moving = 0;

    /** How many copies each fixed step are taken out and placed again as new entities */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Churn = 0;

    /** How many copies each fixed step change to the next of the grid's meshes */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Swaps = 0;

    /** How many copies, spread over the grid, have a point light above them */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(100000))
    int32 Lights = 0;

    /** How bright each light is */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cd"))
    float LightIntensity = 100.0f;

    /** Where each light ends; 0 ends it where it falls to 1 lux */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float LightRange = 600.0f;

    /** How high above its copy each light hovers */
    MPROPERTY(EditAnywhere, Units("cm"))
    float LightHeight = 150.0f;

    /** The colors the lights take in turn */
    static constexpr FColor LightColors[] = {FColor(255, 196, 140), FColor(140, 196, 255), FColor(255, 140, 196), FColor(196, 255, 140)};

    /** The placed copies, in grid order */
    TArray<MEntity> Copies;

    /** Where the grid starts: its entity's place when the scene started */
    FVector Origin;

    /** Counts the churned copies, to pick the next one */
    int64 ChurnCursor = 0;

    /** The seconds the moving copies have moved */
    float MovingSeconds = 0.0f;

    /** Counts the copies that changed their mesh, to pick the next one */
    int64 SwapCursor = 0;
};
