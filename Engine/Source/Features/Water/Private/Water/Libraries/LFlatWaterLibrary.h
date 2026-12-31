#pragma once

#include "Core/CoreMinimal.h"
#include "Water/Types/WaterTypes.h"

// What a 2D scene shows of water, and where its surface is there
class LFlatWaterLibrary final
{
public: // Functions
    LFlatWaterLibrary() = delete;

    /** The triangles of water with Cuts, with room over its surface for waves WaveHeight high */
    [[nodiscard]] static struct FFlatWaterMesh MakeCut(TArrayView<const FWaterCut> Cuts, float WaveHeight);

    /** The triangles of the meshes that Body makes of Source. Each corner is as deep as it is away from the shore, up to Reach. There are as
     * many of them as it takes for that to be right everywhere, up to Error */
    [[nodiscard]] static FFlatWaterMesh MakeSurface(const struct FWaterBody& Body, const FWaterSource& Source, float Reach, float Error);

    /** The surface of water with Cuts that Point, along the entity's Y and Z, is under, or else the highest below it. False with neither */
    [[nodiscard]] static bool FindSurface(TArrayView<const FWaterCut> Cuts, float Flow, FVector2 Point, FWaterSurface& Out);

private: // Functions
    /** Cuts each side of the triangles of Mesh in two where the depth in its middle is off by more than Error. True when it cut one */
    [[nodiscard]] static bool Refine(FFlatWaterMesh& Mesh, const FWaterBody& Body, const FWaterSource& Source, float Reach, float Error);
};
