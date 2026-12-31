#pragma once

#include "Core/CoreMinimal.h"

// The buttons of a mouse
enum class EMouseButton : uint8
{
    Left,
    Right,
    Middle,
    Back,    // The side button nearer the user
    Forward, // The side button farther from the user

    Count, // The number of buttons; not a button
};

// What a finger does on a touch screen
enum class EFingerStep : uint8
{
    Down, // It touches the screen
    Move, // It goes on to another place
    Up,   // It leaves the screen
};

// How to start a program
struct FProcessDesc final
{
    /** The program to run, then its arguments */
    TArray<FString> Arguments;

    /** The directory the program starts in. Empty means the current directory */
    FString WorkingDirectory;

    /** Environment variables that it gets besides those of this program, by name */
    TMap<FString, FString> Variables;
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

    /** True for a window the GPU draws into; never on a video driver with no screen, as in tests */
    bool bGpuSurface = false;

    /** True to draw without showing a window, for machines without a display */
    bool bOffscreen = false;

    /** True to keep the window hidden until Show, such as while a splash is there */
    bool bHidden = false;
};

// What a splash says while a program starts
struct FSplashDesc final
{
    /** What opens, such as the name of a project */
    FString Title;

    /** A few words after the title, such as "in the editor" */
    FString Detail;

    /** What happens, in capitals at the top left, such as "OPENING PROJECT" */
    FString Kind;

    /** The small text at the top right, such as the version */
    FString Corner;

    /** The font files of Inter, Inter SemiBold and JetBrains Mono; missing ones use system fonts */
    TArray<TArrayView<const uint8>> Fonts;
};
