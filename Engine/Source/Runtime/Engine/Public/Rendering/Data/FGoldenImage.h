#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Rendering/Data/FImage.h"

// A golden-image test: a scene drawn offscreen at a fixed size and frame, then compared with a
// stored picture of how it must look. Read from a .toml file; the stored picture is the .png
// file of the same name beside it
//
//     [Golden]
//     Scene = "6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913"
//     Frames = 30
//     Width = 640
//     Height = 360
//     Exec = "show exposure"
//     Tolerance = 6
//     MaxDifferentPercent = 0.5
struct FGoldenImage final
{
    /** The test's name: its file's name without the extension */
    FString Name;

    /** The stored picture */
    FString ReferencePath;

    /** The scene drawn */
    FAssetId Scene;

    /** The frame that is captured, once every asset has loaded */
    uint64 Frames = 30;

    /** The size of the picture, in pixels */
    int32 Width = 640;
    int32 Height = 360;

    /** Console commands run at the start, separated by ';' */
    FString Exec;

    /** How far a channel of a pixel may be from the stored one, out of 255, and still match */
    int32 Tolerance = 6;

    /** The share of pixels, in percent, that may differ before the test fails */
    float MaxDifferentPercent = 0.5f;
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
