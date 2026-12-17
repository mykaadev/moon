#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// How a mesh is imported, saved in its .meta file under [Import]. Only values that differ from
// the defaults are written:
//
//     Rock.glb.meta    [Asset]
//                      Id = "f256abee-6782-4fcc-9404-10eaddb24792"
//                      Type = "Mesh"
//
//                      [Import]
//                      Scale = 0.01
struct MSTRUCT(DisplayName("Import")) FMeshImportSettings final
{
    /** How many times larger the mesh is than its file says, which is in meters */
    MPROPERTY(EditAnywhere, ClampMin(0.0001f),
        Tooltip("How many times larger than in the file. The file is in meters: for a model made in centimeters, 0.01"))
    float Scale = 1.0f;

    /** True when the mesh is to be cut into clusters, with levels of detail the GPU picks for each cluster. Nothing
     *  reads it yet, so the editor does not show it */
    MPROPERTY()
    bool bSelene = false;

    /** True when both import the mesh the same way */
    [[nodiscard]] bool operator==(const FMeshImportSettings& Other) const = default;
};
