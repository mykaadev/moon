#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "ProceduralContent/Noise/Types/NoiseTypes.h"
#include "Terrain/Modifiers/Types/FTerrainPatch.h"

// What a terrain modifier does to the ground in its area: a kind, to which any module can add types. Its functions run
// on workers, so they only read
struct MSTRUCT(Kind, DisplayName("Terrain Action")) FTerrainAction
{
    virtual ~FTerrainAction() = default;

    /** Changes the Points and the paint of Patch by its Shares */
    virtual void Apply(FTerrainPatch& Patch) const;

    /** How many samples away it looks from the one it changes */
    [[nodiscard]] virtual int32 GetReach() const { return 0; }

    /** How far beyond its area it may change the ground, in centimeters; above 0 it also runs where no Share is above 0 */
    [[nodiscard]] virtual float GetSpread() const { return 0.0f; }

    /** The height image that it reads, which Patch then has; empty for none */
    [[nodiscard]] virtual FAssetId GetImage() const { return FAssetId(); }
};

// Moves the ground up or down
struct MSTRUCT(DisplayName("Raise"), Category("Shape"), Tooltip("Moves the ground up, or down below 0")) FTerrainRaiseAction final : public FTerrainAction
{
    /** How far it goes up; below 0 it goes down */
    MPROPERTY(EditAnywhere, Units("cm"))
    float Height = 500.0f;

    void Apply(FTerrainPatch& Patch) const override;
};

// Moves the ground to the height of the area, such as for a road or the place of a house
struct MSTRUCT(DisplayName("Flatten"), Category("Shape"), Tooltip("Moves the ground to the height of the entity or its spline"))
FTerrainFlattenAction final : public FTerrainAction
{
    /** How far above the area it moves the ground */
    MPROPERTY(EditAnywhere, Units("cm"))
    float Offset = 0.0f;

    /** True when it takes away ground that is higher */
    MPROPERTY(EditAnywhere, Tooltip("Takes away ground that is higher"))
    bool bCut = true;

    /** True when it fills up ground that is lower */
    MPROPERTY(EditAnywhere, Tooltip("Fills up ground that is lower"))
    bool bFill = true;

    void Apply(FTerrainPatch& Patch) const override;
};

// Digs a bed below the height of the area, such as for a river or a lake
struct MSTRUCT(DisplayName("Carve"), Category("Shape"), Tooltip("Digs a bed below the height of the entity or its spline, such as a river's"))
FTerrainCarveAction final : public FTerrainAction
{
    /** How far below the area its deepest ground lies */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Depth = 200.0f;

    /** How far from the edge of the area the bed is as deep as it gets */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"), Tooltip("How far from the edge of the area it is as deep as it gets"))
    float Bank = 300.0f;

    void Apply(FTerrainPatch& Patch) const override;
};

// Adds hills, bumps or ridges
struct MSTRUCT(DisplayName("Noise"), Category("Shape"), Tooltip("Adds hills, bumps or ridges")) FTerrainNoiseAction final : public FTerrainAction
{
    /** How far it moves the ground up and down at most */
    MPROPERTY(EditAnywhere, Units("cm"))
    float Height = 200.0f;

    /** What the bumps look like */
    MPROPERTY(EditAnywhere)
    FNoiseSettings Noise;

    void Apply(FTerrainPatch& Patch) const override;
};

// Adds the shape of a height image, stretched over the area
struct MSTRUCT(DisplayName("Stamp"), Category("Shape"), Tooltip("Adds the shape of a height image, stretched over the area"))
FTerrainStampAction final : public FTerrainAction
{
    /** A 16-bit grayscale image */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
    FAssetId Image;

    /** How far white moves the ground up; black leaves it */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far white moves the ground up. Black leaves it"))
    float Height = 1000.0f;

    void Apply(FTerrainPatch& Patch) const override;
    FAssetId GetImage() const override { return Image; }
};

// Cuts slopes into steps
struct MSTRUCT(DisplayName("Terrace"), Category("Shape"), Tooltip("Cuts slopes into steps")) FTerrainTerraceAction final : public FTerrainAction
{
    /** How high each step is */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Step = 300.0f;

    /** How much of a step is flat, from 0 for the slope as it was to 1 for walls */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Sharpness = 0.7f;

    void Apply(FTerrainPatch& Patch) const override;
};

// Evens out bumps
struct MSTRUCT(DisplayName("Smooth"), Category("Shape"), Tooltip("Evens out bumps")) FTerrainSmoothAction final : public FTerrainAction
{
    /** How many samples around each one it evens out */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(8), Tooltip("How many points of the ground around each one it evens out"))
    int32 Reach = 2;

    void Apply(FTerrainPatch& Patch) const override;
    int32 GetReach() const override { return LMathLibrary::Clamp(Reach, 1, 8); }
};

// Paints one of the terrain's surfaces
struct MSTRUCT(DisplayName("Paint"), Category("Surface"), Tooltip("Paints one of the terrain's surfaces")) FTerrainPaintAction final : public FTerrainAction
{
    /** The number of the surface in the terrain's Layers, counted from 1 */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(16), Tooltip("The number of the surface in the terrain's Layers, from 1"))
    int32 Surface = 2;

    /** How much of what was there it covers, from 0 to 1 */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Strength = 1.0f;

    /** How steep the ground is that it paints, from X to Y degrees */
    MPROPERTY(EditAnywhere, Tooltip("Paints only ground from X to Y degrees steep: 0 is flat, 90 a wall"))
    FVector2 Slope = FVector2(0.0f, 90.0f);

    /** How far its edge wanders in and out, so it does not look drawn with a ruler */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), Units("cm"), Tooltip("How far its edge wanders in and out, so it looks grown and not drawn"))
    float Ragged = 0.0f;

    /** How wide the seam to the ground around it is; 0 fades as far as the modifier does */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), Units("cm"), Tooltip("How wide the seam to the ground around it is. 0: as wide as the modifier's Falloff"))
    float Seam = 100.0f;

    void Apply(FTerrainPatch& Patch) const override;
    float GetSpread() const override { return Ragged + Seam; }
};
