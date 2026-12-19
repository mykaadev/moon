#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// How a picture is imported, saved in its asset file under [Import]
struct MSTRUCT(DisplayName("Import")) FTextureImportSettings final
{
    /** True when the picture keeps square pixels where shown larger */
    MPROPERTY(EditAnywhere, DisplayName("Sharp Pixels"),
        Tooltip("For pixel art: each pixel stays a sharp square when the picture shows larger. Off blends them"))
    bool bSharpPixels = false;

    /** True when both import the picture the same way */
    [[nodiscard]] bool operator==(const FTextureImportSettings& Other) const = default;
};
