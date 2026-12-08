#pragma once

#include "Assets/FAssetId.h"
#include "Audio/AudioTypes.h"
#include "Audio/FSoundCue.h"
#include "Behaviors/BehaviorsTypes.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Fills a square grid ahead of its entity with copies of a mesh when its scene starts, as a load
// for the renderer, the shadows and the world. Rows run along X from the entity, centered on it
// across Y; copies can stand in stacks. Some copies can bob up and down each fixed step, some can
// be taken out and placed again as new entities each frame, some can change their mesh each frame,
// and point lights can hover over some of them. With bodies, the copies fall, stack and bump into
// each other. Sounds can play in loops and from copies in turn, and copies can carry name tags
// that the game's UI draws over them
class MStressGrid final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnStart() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnUpdate(float DeltaTime) override;
    void OnDisable() override;
    //~ End MBehavior

    /** The placed copies, in grid order */
    [[nodiscard]] TArrayView<const MEntity> GetCopies() const { return Copies; }

    /** True when copy Index carries a name tag */
    [[nodiscard]] bool IsTagged(int32 Index) const { return IsSpread(Index, Tags); }

    /** How full copy Index's tag bar is, from 0 to 1; it rises and falls with game time */
    [[nodiscard]] float GetTagFill(int32 Index) const;

private:
    /** Places copy Index of the grid */
    [[nodiscard]] MEntity PlaceCopy(int32 Index) const;

    /** Gives Copy, copy Index, the body that Bodies asks for */
    void AddBody(MEntity Copy, int32 Index) const;

    /** Gives the next SwapsPerFrame copies the next of the grid's meshes */
    void SwapMeshes();

    /** Starts the looping sounds and this frame's short sounds */
    void PlaySounds();

    /** Places the point light over copy Index, the Number-th light */
    void PlaceLight(int32 Index, int32 Number) const;

    /** Where copy Index stands, in the world */
    [[nodiscard]] FVector GetCopyLocation(int32 Index) const;

    /** True when Index is one of Chosen copies spread evenly over the grid */
    [[nodiscard]] bool IsSpread(int32 Index, int32 Chosen) const;

private: // Variables
    /** The mesh of each copy */
    MPROPERTY(EditAnywhere, AssetType("Mesh"))
    FAssetId Mesh{};

    /** The mesh of every other copy; none places Mesh everywhere */
    MPROPERTY(EditAnywhere, AssetType("Mesh"))
    FAssetId AlternateMesh{};

    /** A mesh spread evenly among the copies, Accents of them */
    MPROPERTY(EditAnywhere, AssetType("Mesh"))
    FAssetId AccentMesh{};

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

    /** How many copies each frame are taken out and placed again as new entities */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Churn = 0;

    /** For how many frames the copies churn, so the end matches a grid that never churned */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 ChurnFrames = 240;

    /** How many copies each frame change to the next of the grid's meshes */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Swaps = 0;

    /** How many copies, spread over the grid, carry a name tag with a bar */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(100000))
    int32 Tags = 0;

    /** The sound that plays in loops, Loops of them at once */
    MPROPERTY(EditAnywhere)
    FSoundCue LoopSound{};

    /** How many loops of LoopSound play at once */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(100000))
    int32 Loops = 0;

    /** The short sound that copies play in turn, each at its copy's place */
    MPROPERTY(EditAnywhere)
    FSoundCue ShotSound{};

    /** How many copies each frame start ShotSound */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(10000))
    int32 Shots = 0;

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
    static constexpr FColor LightColors[] = {{255, 196, 140}, {140, 196, 255}, {255, 140, 196}, {196, 255, 140}};

    /** How many colors the lights take in turn */
    static constexpr int32 LightColorCount = 4;

    /** The placed copies, in grid order */
    TArray<MEntity> Copies;

    /** Where the grid starts: its entity's place when the scene started */
    FVector Origin;

    /** The frames left to churn */
    int32 ChurnFramesLeft = 0;

    /** Counts the churned copies, to pick the next one */
    int64 ChurnCursor = 0;

    /** The seconds the moving copies have moved */
    float MovingSeconds = 0.0f;

    /** Counts the copies that changed their mesh, to pick the next one */
    int64 SwapCursor = 0;

    /** Counts the short sounds started, to pick the next copy */
    int64 ShotCursor = 0;

    /** The looping sounds playing */
    TArray<FSoundHandle> LoopHandles;
};
