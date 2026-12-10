#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// A pixel of a golden-image test whose light must read a given luminance
struct FGoldenProbe final
{
    /** The pixel, from the top-left corner of the picture */
    FVector2 Pixel;

    /** The luminance it must read, in nits */
    float Nits = 0.0f;
};

// A golden-image test: a scene drawn offscreen at a fixed size and frame, then compared with a
// stored picture of how it must look. Read from a .toml file; the stored picture is the .png
// file of the same name beside it. Probes, when given, are read after the picture and must
// match their luminance within ProbeTolerance percent
//
//     [Golden]
//     Scene = "6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913"
//     Frames = 30
//     Width = 640
//     Height = 360
//     Exec = "show exposure"
//     NeedsConsole = false
//     Arguments = "-Play"
//     Tolerance = 6
//     MaxDifferentPercent = 0.5
//     Probes = [{Pixel = [320, 180], Nits = 1650.0}]
//     ProbeTolerance = 2.0
struct FGoldenImage final
{
    /** The test's name: its file's name without the extension */
    FString Name;

    /** The stored picture */
    FString ReferencePath;

    /** The scene drawn */
    FAssetId Scene;

    /** The frame that is captured, counted from when the assets the scene asked for at the start have loaded */
    uint64 Frames = 30;

    /** The size of the picture, in pixels */
    int32 Width = 640;
    int32 Height = 360;

    /** Console commands run at the start, separated by ';' */
    FString Exec;

    /** Whether the scene itself runs console commands, such as a tour through the view modes. Builds
     *  without the console, like Shipping, leave such a test out */
    bool bNeedsConsole = false;

    /** The game's own command-line options the test adds before the game starts, such as -Play. Shipping
     *  builds leave such a test out */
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
