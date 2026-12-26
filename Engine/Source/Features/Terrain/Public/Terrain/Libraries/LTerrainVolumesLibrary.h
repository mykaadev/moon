#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"
#include "Terrain/Types/FTerrainGround.h"
#include "Terrain/Types/FTerrainVolumeSet.h"

// Questions about the caves, tunnels and arches of a terrain. They see the ground as a field: how far below its surface a
// point is, above 0 in the ground and below 0 in the air
class LTerrainVolumesLibrary final
{
public: // Functions
    LTerrainVolumesLibrary() = delete;

    /** The volumes Places, whose Values and Source are set, of Ground, which has Layers surfaces. Around them its points
     * are at most Detail centimeters apart where that is finer than its samples. Null for none */
    [[nodiscard]] static TSharedPtr<const FTerrainVolumeSet> Make(
        const FTerrainGround& Ground, TArray<FTerrainVolumePlace> Places, float Detail, int32 Layers);

    /** Sets how far each of Points lies outside of Place's shape, with its rough walls */
    static void Measure(const FTerrainVolumePlace& Place, float Cell, TArrayView<const FVector> Points,
        TArray<float>& OutDistances);

    /** The field Solid after a volume with Values whose shape is Distance away; sets how much of the result is the field
     * as it was, from 0 to 1 */
    [[nodiscard]] static float Combine(
        const CTerrainVolumeComponent& Values, float Solid, float Distance, float& OutKept);

    /** The field at Point; sets whether a volume changed it there */
    [[nodiscard]] static float Sample(const FTerrainGround& Ground, const FVector& Point, bool& bOutChanged);

    /** The distance, in lengths of Direction, to the first wall of a volume on the line from Start */
    [[nodiscard]] static TOptional<float> Raycast(
        const FTerrainGround& Ground, const FVector& Start, const FVector& Direction, float MaxDistance);

    /** Sets the box, seen from above, that the samples of Rect lie in, also those moved sideways */
    static void GetBox(const FTerrainGround& Ground, const FTerrainRect& Rect, FVector2& OutMin, FVector2& OutMax);

    /** True when a volume can change the ground in the box from Min to Max seen from above */
    [[nodiscard]] static bool Touches(const FTerrainVolumePlace& Place, FVector2 Min, FVector2 Max);

    /** A hash of the volumes that can change the ground in the box from Min to Max, continuing Seed */
    [[nodiscard]] static uint64 GetKey(uint64 Seed, const FTerrainVolumeSet& Set, FVector2 Min, FVector2 Max);
};
