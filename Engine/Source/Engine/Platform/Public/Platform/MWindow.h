#pragma once

#include "CoreMinimal.h"
#include "Platform/PlatformTypes.h"

// A window of the program and the platform layer under it, which starts with the first window and
// stops when the last one closes; devices opened through the layer, such as gamepads, must be
// closed before that. The window is resizable and sharp on high-density displays
//
//     TResult<TUniquePtr<MWindow>> Window = MWindow::Create({.Title = "Moon Miner", .bVulkan = true});
//     const FVector2 Pixels = Window.GetValue()->GetSizeInPixels();
class MWindow final
{
public: // Functions
    /** Starts the platform layer unless a window is open already, and opens the window. Fails with a readable error, for example when there is no display */
    [[nodiscard]] static TResult<TUniquePtr<MWindow>> Create(const FWindowDesc& Desc);

    /** Closes the window, and stops the platform layer when it was the last one open */
    ~MWindow();

    MWindow(const MWindow&) = delete;
    MWindow& operator=(const MWindow&) = delete;

    /** The size of the window's drawable area, in pixels */
    [[nodiscard]] FVector2 GetSizeInPixels() const;

    /** True while the window is minimized and shows nothing */
    [[nodiscard]] bool IsMinimized() const;

    /** The UI's scale on this display: its content scale without its pixel density, which the renderer already applies; at least 1 */
    [[nodiscard]] float GetUIScale() const;

    /** Hides the cursor and reads only the mouse's motion, or puts the cursor back where it was when the hold began */
    void HoldMouse(bool bHold);

    /** True while the window reads only the mouse's motion, with the cursor hidden */
    [[nodiscard]] bool IsHoldingMouse() const { return bHoldingMouse; }

    /** The platform's name of the video driver, such as "x11" or "offscreen" */
    [[nodiscard]] static FStringView GetVideoDriver();

    /** True on a video driver with no screen to show on, as in tests */
    [[nodiscard]] static bool IsHeadless();

    /** The platform's window, for the code that talks to the platform directly: the GPU surface, the UI's input and the native dialogs */
    [[nodiscard]] struct SDL_Window* GetPlatformHandle() const { return Handle; }

private:
    /** Constructor */
    MWindow() = default;

private: // Variables
    /** How many windows are open; the platform layer runs while there is one */
    static int32 OpenCount;

    /** The platform's window; null until it opens */
    struct SDL_Window* Handle = nullptr;

    /** True while the window reads only the mouse's motion */
    bool bHoldingMouse = false;

    /** Where the cursor was when the mouse was held, in window points, to put it back there */
    FVector2 HoldPlace{};
};
