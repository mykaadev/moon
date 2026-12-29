#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Modifiers/Types/TerrainAreas.h"

// The shape of a cave, a tunnel or an arch in a terrain: a kind, to which any module can add types. Its functions run on
// workers, so they only read
struct MSTRUCT(Kind, DisplayName("Terrain Shape")) FTerrainShape
{
    virtual ~FTerrainShape() = default;

    /** The box around the shape, in the terrain's space. False when there is no shape */
    [[nodiscard]] virtual bool GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const;

    /** Sets how far each of Points lies outside of the shape, in centimeters; below 0 inside. Far away and deep inside
     * it may give less than that, but the sign must be right */
    virtual void Measure(
        const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const;

    /** Lines to draw around the shape, each a list of points in the terrain's space */
    [[nodiscard]] virtual TArray<TArray<FVector>> GetOutlines(const FTerrainAreaSource& Source) const;
};

// Along the Spline of the entity, which is the middle of its floor
struct MSTRUCT(DisplayName("Tunnel"), Tooltip("Along the entity's Spline, which is the middle of its floor and says how wide it is"))
FTerrainTunnelShape final : public FTerrainShape
{
    /** How high it is above the spline */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How high it is above the spline"))
    float Height = 400.0f;

    /** How round its ceiling is, from 0 for a square one to 1 for an arch */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How round its ceiling is: 0 is square, 1 an arch"))
    float Roundness = 0.8f;

    /** How far it goes on beyond the ends of the spline, so that it opens out of a slope */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How far it goes on beyond the ends of the spline, so that it opens out of a slope"))
    float Beyond = 300.0f;

    bool GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const override;
    TArray<TArray<FVector>> GetOutlines(const FTerrainAreaSource& Source) const override;
};

// A ball or a flat round room around the entity
struct MSTRUCT(DisplayName("Cave"), Tooltip("A ball or a flat round room around the entity")) FTerrainCaveShape final : public FTerrainShape
{
    /** How long it is along the entity's axes; the entity's scale stretches it */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    FVector Size = FVector(1600.0f, 1600.0f, 900.0f);

    /** How much of its lower half is a flat floor, from 0 for none to 1 for all of it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How much of its lower half is filled up to a flat floor: 0 is none, 1 all of it"))
    float Floor = 0.6f;

    bool GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const override;
    TArray<TArray<FVector>> GetOutlines(const FTerrainAreaSource& Source) const override;
};

// A box around the entity, turned with it
struct MSTRUCT(DisplayName("Box"), Tooltip("A box around the entity, turned with it, such as for a cellar or a doorway"))
FTerrainBoxShape final : public FTerrainShape
{
    /** How long it is along the entity's axes; the entity's scale stretches it */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    FVector Size = FVector(1000.0f, 1000.0f, 400.0f);

    /** How round its edges are */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How round its edges are"))
    float Rounding = 50.0f;

    bool GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const override;
    TArray<TArray<FVector>> GetOutlines(const FTerrainAreaSource& Source) const override;
};

// A bow that stands on the ground at the entity, across its forward axis
struct MSTRUCT(DisplayName("Arch"), Tooltip("A bow that stands at the entity, across the way it faces")) FTerrainArchShape final : public FTerrainShape
{
    /** How far apart its feet are */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How far apart its feet are"))
    float Width = 2000.0f;

    /** How high its middle is */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How high the middle of the bow is"))
    float Height = 1200.0f;

    /** How thick it is at the top; its feet are thicker */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How thick it is at the top. Its feet are thicker"))
    float Thickness = 400.0f;

    /** How deep its feet go into the ground */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How deep its feet go into the ground"))
    float Depth = 400.0f;

    bool GetBounds(const FTerrainAreaSource& Source, FVector& OutMin, FVector& OutMax) const override;
    void Measure(const FTerrainAreaSource& Source, TArrayView<const FVector> Points, TArrayView<float> OutDistances) const override;
    TArray<TArray<FVector>> GetOutlines(const FTerrainAreaSource& Source) const override;

private: // Functions
    /** The middle line of the bow, from one foot to the other, in the terrain's space */
    [[nodiscard]] TArray<FVector> GetLine(const FTerrainAreaSource& Source) const;

    /** Half its thickness at Height of the ends of a piece above the entity, as a share of the whole height */
    [[nodiscard]] float GetRadius(const FTerrainAreaSource& Source, float Share) const;
};
