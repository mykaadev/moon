#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FGoldenImage.h"

// Golden-image tests: reads a test's file and compares a captured picture with the stored one
class LGoldenImagesLibrary final
{
public: // Functions
    LGoldenImagesLibrary() = delete;

    /** Reads the golden-image test at FilePath, a .toml file */
    [[nodiscard]] static TResult<FGoldenImage> Load(FStringView FilePath);

    /** Reads a golden-image test from Text; FilePath names it and places its stored picture */
    [[nodiscard]] static TResult<FGoldenImage> Parse(FStringView Text, FStringView FilePath);

    /** Compares Actual with Reference per pixel; fails when sizes differ or not Rgba8 */
    [[nodiscard]] static TResult<FImageComparison> Compare(
        const FImage& Actual, const FImage& Reference, int32 Tolerance, float MaxDifferentPercent);
};
