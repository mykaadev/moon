#pragma once

#include "CoreMinimal.h"

// How a mesh is imported, saved in its asset file under [Import]; only non-defaults are written
struct MSTRUCT(DisplayName("Import")) FMeshImportSettings final
{
    /** How many times larger the mesh is than its file says, which is in meters */
    MPROPERTY(EditAnywhere, ClampMin(0.0001f),
        Tooltip("How many times larger than in the file. The file is in meters: for a model made in centimeters, 0.01"))
    float Scale = 1.0f;

    /** True when the cook cuts the mesh into clusters, of which only those in sight are drawn */
    MPROPERTY(EditAnywhere, DisplayName("Selene"),
        Tooltip("Cut the mesh into small groups of triangles, draw only the groups in sight, and use simpler ones far away. For meshes with many thousand triangles"))
    bool bSelene = false;

    /** True when both import the mesh the same way */
    [[nodiscard]] bool operator==(const FMeshImportSettings& Other) const = default;
};
