#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Fills a square grid ahead of its entity with copies of a mesh when its scene starts, as a load
// for the renderer, the shadows and the world. Rows run along X from the entity, centered on it
// across Y. Some copies can bob up and down each fixed step, some can be taken out and placed
// again as new entities each frame, and point lights can hover over some of them
class MStressGrid final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnStart() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnUpdate(float DeltaTime) override;
    //~ End MBehavior

private:
    /** Places copy Index of the grid */
    [[nodiscard]] MEntity PlaceCopy(int32 Index) const;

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

    /** How many copies, spread over the grid, bob a meter up and down, each step */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Moving = 0;

    /** How many copies each frame are taken out and placed again as new entities */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1000000))
    int32 Churn = 0;

    /** For how many frames the copies churn, so the end matches a grid that never churned */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 ChurnFrames = 240;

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
};
