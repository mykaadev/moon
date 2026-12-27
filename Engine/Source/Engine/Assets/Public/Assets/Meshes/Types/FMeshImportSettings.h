#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"

// How a mesh is imported, saved in its asset file under [Import]; only non-defaults are written
struct MSTRUCT(DisplayName("Import")) FMeshImportSettings final
{
    /** How many times larger the mesh is than its file says, which is in meters */
    MPROPERTY(EditAnywhere, ClampMin(0.0001f),
        Tooltip("How many times larger than in the file. The file is in meters: for a model made in centimeters, 0.01"))
    float Scale = 1.0f;

    /** How soft it is in the wind, and when something walks through it. One that stands still leaves it to the parts of the model */
    MPROPERTY(EditAnywhere, DisplayName("Softness"),
        Tooltip("How far it bends in the wind of the scene, and away from what walks through it. Without a Bend and a Flutter the model says it, "
                "with the custom properties of its materials"))
    FWindSway Wind;

    /** True when both import the mesh the same way */
    [[nodiscard]] bool operator==(const FMeshImportSettings& Other) const = default;
};
