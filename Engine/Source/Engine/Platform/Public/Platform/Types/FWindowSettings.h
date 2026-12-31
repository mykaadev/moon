#pragma once

#include "Core/CoreMinimal.h"

// How the window of a game stands on the screen
enum class EWindowMode : uint8
{
    Windowed,             // With a title bar, among the other windows
    BorderlessFullScreen, // Over the whole display, without changing the display's own mode
};

// The settings of a game's window, such as window.Mode, read as it opens and after each change
struct FWindowSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "window";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Window";

    /** How the window stands on the screen */
    MPROPERTY(Setting, Tooltip("How the window of the game stands on the screen. The editor's window does not follow it"))
    EWindowMode Mode = EWindowMode::Windowed;

    /** The width while it is not full screen, in screen points */
    MPROPERTY(Setting, ClampMin(320.0f), Units("px"), Tooltip("The width of the game's window while it is not full screen. A display with less room makes it smaller"))
    int32 Width = 1280;

    /** The height while it is not full screen, in screen points */
    MPROPERTY(Setting, ClampMin(240.0f), Units("px"), Tooltip("The height of the game's window while it is not full screen. A display with less room makes it smaller"))
    int32 Height = 720;

    /** True when the game waits while the player is in another window */
    MPROPERTY(Setting, DisplayName("Pause Without Focus"), Tooltip("The game waits, without a sound, while the player is in another window"))
    bool bPauseWithoutFocus = false;
};
