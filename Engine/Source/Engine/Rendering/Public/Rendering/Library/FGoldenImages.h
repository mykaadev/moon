#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FGoldenImage.h"

// Golden-image tests: reads a test's file and compares a captured picture with the stored one
class FGoldenImages final
{
public: // Functions
    FGoldenImages() = delete;

    /** Reads the golden-image test at FilePath, a .toml file */
    [[nodiscard]] static TResult<FGoldenImage> Load(FStringView FilePath);

    /** Reads a golden-image test from Text; FilePath names it and places its stored picture */
    [[nodiscard]] static TResult<FGoldenImage> Parse(FStringView Text, FStringView FilePath);

    /**
     * Actual compared with Reference, pixel by pixel: a pixel differs when a channel is more than Tolerance away. Fails
     * when the sizes differ or either is not Rgba8
     */
    [[nodiscard]] static TResult<FImageComparison> Compare(
        const FImage& Actual, const FImage& Reference, int32 Tolerance, float MaxDifferentPercent);
};
