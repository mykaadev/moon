#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainGround.h"
#include "Terrain/Types/TerrainTypes.h"

// The brushes that sculpt a terrain: each moves the samples around a point, in the terrain's space
class LTerrainBrushesLibrary final
{
public: // Functions
    LTerrainBrushesLibrary() = delete;

    /** Works Brush once at Stamp on Ground, and changes Sculpt, which starts as the ground's; returns what it touched */
    static FTerrainRect Apply(const FTerrainGround& Ground, const FTerrainBrush& Brush, const FTerrainStamp& Stamp,
        FTerrainSculpt& Sculpt);

    /** Works Brush from From to Stamp's middle, in steps short enough to leave no gaps, sharing Stamp's time */
    static void ApplyLine(FTerrainGround& Ground, const FTerrainBrush& Brush, const FVector& From,
        const FTerrainStamp& Stamp);

    /** How much of a brush works Distance centimeters from its middle, from 0 to 1 */
    [[nodiscard]] static float GetWeight(const FTerrainBrush& Brush, float Distance);

    /** The direction the ground within Radius of Center faces on average */
    [[nodiscard]] static FVector GetNormal(const FTerrainGround& Ground, const FVector& Center, float Radius);

    /** How much of ground that faces Normal lies within Slope degrees, from 0 to 1 */
    [[nodiscard]] static float GetSlopeShare(FVector2 Slope, const FVector& Normal);

    /** The name of Kind, as commands and people write it */
    [[nodiscard]] static FStringView GetName(ETerrainBrush Kind);

    /** The kind that Name names, without regard to case; unset for none */
    [[nodiscard]] static TOptional<ETerrainBrush> FindKind(FStringView Name);

public: // Variables
    /** Every kind of brush, in the order people see them */
    static constexpr TStaticArray<ETerrainBrush, 8> Kinds = {ETerrainBrush::Raise, ETerrainBrush::Lower,
        ETerrainBrush::Smooth, ETerrainBrush::Flatten, ETerrainBrush::Noise, ETerrainBrush::Erase,
        ETerrainBrush::Paint, ETerrainBrush::Unpaint};

private: // Types
    /** The samples that a brush works on */
    struct FWork final
    {
        /** Which samples they are */
        FTerrainRect Rect;

        /** How much the brush works on each, from 0 to 1, row after row */
        TArray<float> Weights;

        /** Where each is now */
        TArray<FVector> Points;
    };

private: // Functions
    /** The samples of Ground under Brush at Center */
    [[nodiscard]] static FWork Gather(const FTerrainGround& Ground, const FTerrainBrush& Brush, const FVector& Center);

    /** Paints Sculpt, or takes its paint off, under Brush for Stamp's time */
    static void Paint(const FTerrainGround& Ground, const FTerrainBrush& Brush, const FTerrainStamp& Stamp,
        const FWork& Work, FTerrainSculpt& Sculpt);

    /** Moves Work's points toward the middle of the samples Step away on each side */
    static void Smooth(FWork& Work, const FTerrainGround& Ground, int32 Step, float Rate);

    /** The share of the way that a brush working at Rate each second goes in Time, for a sample of Weight */
    [[nodiscard]] static float GetShare(float Rate, float Weight);
};
