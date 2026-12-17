#pragma once

#include "CoreMinimal.h"
#include "Reflection/PropertyMarkers.h"

// How a picture is imported, saved in its .meta file under [Import]. Only values that differ from the defaults are
// written:
//
//     Hero.png.meta    [Asset]
//                      Id = "0b9d7a52-90f3-4c3e-8d0c-6b7a1d1f2a11"
//                      Type = "Texture"
//
//                      [Import]
//                      bSharpPixels = true
struct MSTRUCT(DisplayName("Import")) FTextureImportSettings final
{
    /** True when the picture keeps square pixels where it shows larger than it is, instead of blending them */
    MPROPERTY(EditAnywhere, DisplayName("Sharp Pixels"),
        Tooltip("For pixel art: each pixel stays a sharp square when the picture shows larger. Off blends them"))
    bool bSharpPixels = false;

    /** True when both import the picture the same way */
    [[nodiscard]] bool operator==(const FTextureImportSettings& Other) const = default;
};
