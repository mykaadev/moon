#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A pixel of a golden-image test whose light must read a given luminance
struct FGoldenProbe final
{
    /** The pixel, from the top-left corner of the picture */
    FVector2 Pixel;

    /** The luminance it must read, in nits */
    float Nits = 0.0f;
};

// A golden-image test: an offscreen scene compared with a stored picture, read from .toml
struct FGoldenImage final
{
    /** The test's name: its file's name without the extension */
    FString Name;

    /** The stored picture */
    FString ReferencePath;

    /** The scene drawn */
    FAssetId Scene;

    /** The frame that is captured, counted from when the starting assets have loaded */
    uint64 Frames = 30;

    /** The size of the picture, in pixels */
    int32 Width = 640;
    int32 Height = 360;

    /** Console commands run at the start, separated by ';' */
    FString Exec;

    /** Whether the scene runs console commands; builds without the console leave such a test out */
    bool bNeedsConsole = false;

    /** The game's extra command-line options for the test; Shipping builds skip it */
    FString Arguments;

    /** How far a channel of a pixel may be from the stored one, out of 255, and still match */
    int32 Tolerance = 6;

    /** The share of pixels, in percent, that may differ before the test fails */
    float MaxDifferentPercent = 0.5f;

    /** Pixels whose luminance is checked after the picture */
    TArray<FGoldenProbe> Probes;

    /** How far a probe may be from its luminance, in percent of it */
    float ProbeTolerance = 2.0f;
};

// How a picture compares with the stored one
struct FImageComparison final
{
    /** How many pixels differ by more than the tolerance, and their share in percent */
    int32 DifferentPixels = 0;
    float DifferentPercent = 0.0f;

    /** The largest difference of any channel, out of 255 */
    int32 LargestDifference = 0;

    /** The stored picture, dimmed and gray, with the differing pixels in red */
    FImage Difference;

    /** True when few enough pixels differ */
    bool bMatches = false;
};
