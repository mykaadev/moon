#pragma once

#include "Assets/Images/Types/FGrayImage.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Types/TerrainTypes.h"

// A small rectangle of a terrain's ground while modifiers work on it, one after the other: where each sample is, what is
// painted on it, and what the area of the modifier at work says of it. Every list has one value for each sample, row
// after row
struct FTerrainPatch final
{
public: // Functions
    /** How many samples there are */
    [[nodiscard]] int32 Num() const { return Rect.Columns * Rect.Rows; }

    /** Covers the sample Index with Surface, counted from 0, by Share of 0 to 1; other paint makes room */
    void Paint(int32 Surface, int32 Index, float Share);

    /** The way the ground faces at the sample Index, from the samples around it */
    [[nodiscard]] FVector GetNormal(int32 Index) const;

public: // Variables
    /** Which samples of the terrain they are */
    FTerrainRect Rect;

    /** Where each sample is now, in the terrain's space */
    TArray<FVector> Points;

    /** How much each surface covers the samples, from 0 to 1: all samples of the first surface, then of the next. Empty
     * while nothing is painted */
    TArray<float> Weights;

    /** How far each sample lies outside of the area, in centimeters seen from above; below 0 inside */
    TArray<float> Distances;

    /** How much the modifier works on each sample, from 0 to 1: 1 inside the area, less where it fades out */
    TArray<float> Shares;

    /** The height of the area itself at each sample, such as that of a spline, in centimeters */
    TArray<float> Heights;

    /** Where each sample lies in the area, from 0 to 1 along both sides: the place on an image stretched over it */
    TArray<FVector2> Places;

    /** The height images that the actions of the terrain's modifiers asked for */
    const TMap<struct FAssetId, TSharedPtr<const FGrayImage>>* Images = nullptr;
};
