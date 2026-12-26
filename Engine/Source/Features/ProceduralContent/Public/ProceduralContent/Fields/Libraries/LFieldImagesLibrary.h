#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Core/CoreMinimal.h"
#include "ProceduralContent/Fields/Types/TGrid2D.h"
#include "ProceduralContent/Noise/Types/NoiseTypes.h"

// Pictures of fields and noise, to look at while you tune them: one pixel for each sample, the first sample at the
// top left, X to the right and Y down. Save one with LImageFileLibrary::SavePng, or show it as a texture
class LFieldImagesLibrary final
{
public: // Functions
    LFieldImagesLibrary() = delete;

    /** Field in grays: Min and below black, Max and above white */
    [[nodiscard]] static FImage FromValues(const TGrid2D<float>& Field, float Min, float Max);

    /** Field of indices, each in the color of its index in Colors; magenta for an index without one */
    [[nodiscard]] static FImage FromIndices(const TGrid2D<int32>& Field, TArrayView<const FColor> Colors);

    /** The noise Settings of Seed over a square of Size centimeters around Center, Pixels wide, in grays */
    [[nodiscard]] static FImage FromNoise(const FNoiseSettings& Settings, uint64 Seed, FVector2 Center, float Size, int32 Pixels);

private: // Functions
    /** An image of Width by Height pixels that are all black */
    [[nodiscard]] static FImage MakeImage(int32 Width, int32 Height);

    /** Sets the pixel (X, Y) of Image to Color */
    static void SetPixel(FImage& Image, int32 X, int32 Y, FColor Color);
};
