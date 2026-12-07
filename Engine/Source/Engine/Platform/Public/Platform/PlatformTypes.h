#pragma once

#include "CoreMinimal.h"

// How to start a program
struct FProcessDesc final
{
    /** The program to run, then its arguments */
    TArray<FString> Arguments;

    /** The directory the program starts in. Empty means the current directory */
    FString WorkingDirectory;
};

// How to open the program's window
struct FWindowDesc final
{
    /** The title bar's text */
    FString Title;

    /** Width, in screen points */
    int32 Width = 1280;

    /** Height, in screen points */
    int32 Height = 720;

    /** True for a window that the GPU draws into with Vulkan; never on a video driver with no screen, as in tests */
    bool bVulkan = false;

    /** True to draw without showing a window, for machines without a display */
    bool bOffscreen = false;
};
