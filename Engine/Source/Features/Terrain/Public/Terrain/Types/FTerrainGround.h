#pragma once

#include "Assets/Images/Types/FGrayImage.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainSculpt.h"
#include "Terrain/Types/FTerrainVolumeSet.h"

// Everything the shape of a terrain comes from. It is only read, so workers can share it
struct FTerrainGround final
{
    /** How far it reaches along X and Y, in centimeters */
    FVector2 Size;

    /** The heights of the image's black and white, in centimeters */
    FVector2 HeightRange;

    /** The samples along a row, toward -Y, and along a column, toward +X */
    int32 Columns = 0;
    int32 Rows = 0;

    /** The height image; null for flat ground */
    TSharedPtr<const FGrayImage> Heights;

    /** What is moved on top of it; null for nothing. It has as many samples as the ground */
    TSharedPtr<const FTerrainSculpt> Sculpt;

    /** One byte for each square between samples, 1 for a hole; null for no holes */
    TSharedPtr<const TArray<uint8>> Holes;

    /** Its caves, tunnels and arches; null for none */
    TSharedPtr<const FTerrainVolumeSet> Volumes;

    /** True when the sculpt holds what the terrain's modifiers did too, so it must not become what brushes made */
    bool bModified = false;
};
