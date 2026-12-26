#pragma once

#include "Core/CoreMinimal.h"
#include "ProceduralContent/Carving/Types/CarvingTypes.h"
#include "ProceduralContent/Fields/Types/TGrid2D.h"
#include "Terrain/Types/FTerrainGround.h"

// Where the sample now at Point goes, both in the terrain's space; called on workers, so it only reads
using FTerrainMove = TFunction<FVector(const FVector& Point)>;

// How a tube cuts a terrain
struct FTerrainCarve final
{
    /** How far the ground beside the tube is bent to meet it, in centimeters */
    float Bank = 500.0f;

    /** True for a flat bed at the tube's middle, such as a road; false for a round one below it, such as a river */
    bool bFlat = false;
};

// Shapes a terrain from code, such as from noise when a level is generated
class LTerrainFillLibrary final
{
public: // Functions
    LTerrainFillLibrary() = delete;

    /** Moves each sample of Ground to where Move says, on Jobs when given */
    static void Shape(FTerrainGround& Ground, const FTerrainMove& Move, class MJobSystem* Jobs = nullptr);

    /** Sets the height of each sample of Ground from Heights, a field over the terrain's X and Y */
    static void SetHeights(FTerrainGround& Ground, const TGrid2D<float>& Heights, class MJobSystem* Jobs = nullptr);

    /** Cuts Tube into Ground as a canyon, a river bed or a road, its points in the terrain's space */
    static void Carve(FTerrainGround& Ground, const TArray<FTubePoint>& Tube, const FTerrainCarve& Carve,
        class MJobSystem* Jobs = nullptr);

private: // Functions
    /** Moves each sample of Rect to where Move says */
    static void ShapeRect(FTerrainGround& Ground, const struct FTerrainRect& Rect, const FTerrainMove& Move,
        class MJobSystem* Jobs);
};
