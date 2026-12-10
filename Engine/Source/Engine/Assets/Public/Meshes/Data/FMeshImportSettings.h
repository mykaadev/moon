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
//                      bSelene = true
struct MSTRUCT(DisplayName("Import")) FMeshImportSettings final
{
    /** True when the mesh is cut into clusters, with levels of detail the GPU picks for each cluster */
    MPROPERTY(EditAnywhere, Category("Import"),
        Tooltip("Cut the mesh into clusters, with levels of detail the GPU picks for each cluster. For dense, still, "
                "opaque meshes"))
    bool bSelene = false;

    /** True when both import the mesh the same way */
    [[nodiscard]] bool operator==(const FMeshImportSettings& Other) const = default;
};
