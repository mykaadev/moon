#pragma once

#include "CoreMinimal.h"
#include "Platform/PlatformTypes.h"

// A window of the program and the platform layer under it, which starts with the first window and
// stops when the last one closes; devices opened through the layer, such as gamepads, must be
// closed before that. The window is resizable and sharp on high-density displays. Each frame it
// hands the platform's events to its listeners, such as the UI and the input
//
//     TResult<TUniquePtr<MWindow>> Window = MWindow::Create({.Title = "Moon Miner", .bGpuSurface = true});
//     Window.GetValue()->AddEventListener([](const SDL_Event& Event) { ... });
//     const bool bCloseRequested = Window.GetValue()->PumpEvents();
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

    /** Calls Listener with every platform event, such as a key, a click or a gamepad that connects, after the listeners added before it. Returns the id that removes it */
    uint32 AddEventListener(TFunction<void(const union SDL_Event&)> Listener);

    /** Stops calling the listener that Id names */
    void RemoveEventListener(uint32 Id);

    /** Hands every waiting platform event to the listeners, then holds or lets go of the mouse as last asked. Returns true when the user asked to close the program */
    [[nodiscard]] bool PumpEvents();

    /** Queues a key press or release, as a hand would make it, for the next PumpEvents, which hands it out before the platform's events, as in automated runs. KeyName is the platform's name of the key, such as "W" or "Return" */
    [[nodiscard]] TResult<void> QueueKey(FStringView KeyName, bool bDown);

    /** Queues typed text, as a hand would type it into the field being edited, for the next PumpEvents, as in automated runs */
    void QueueText(FStringView Text);

    /** Asks to hide the cursor and read only the mouse's motion, or to put the cursor back where it was when the hold began. It applies as the next PumpEvents ends, so no waiting event loses its motion */
    void HoldMouse(bool bHold) { bHoldAsked = bHold; }

    /** True while the window reads only the mouse's motion, with the cursor hidden; a hold asked this frame shows after PumpEvents */
    [[nodiscard]] bool IsHoldingMouse() const { return bHoldingMouse; }

    /** The platform's name of the video driver, such as "x11" or "offscreen" */
    [[nodiscard]] static FStringView GetVideoDriver();

    /** True on a video driver with no screen to show on, as in tests */
    [[nodiscard]] static bool IsHeadless();

    /** The platform's window, for the code that talks to the platform directly: the GPU surface, the UI's input and the native dialogs */
    [[nodiscard]] struct SDL_Window* GetPlatformHandle() const { return Handle; }

private:
    /** A function that gets every platform event, and the id that removes it */
    struct FEventListener final
    {
        /** The id AddEventListener returned */
        uint32 Id = 0;

        /** The function called with each event */
        TFunction<void(const union SDL_Event&)> Call;
    };

    /** A key or text queued for the next PumpEvents */
    struct FQueuedInput final
    {
        /** The typed text; unset for a key */
        TOptional<FString> Text;

        /** The key's platform scancode, a physical key position */
        uint32 Scancode = 0;

        /** True for a press, false for a release */
        bool bDown = false;
    };

    /** Constructor */
    MWindow() = default;

    /** Calls every listener with Event, in the order they were added */
    void HandOut(const union SDL_Event& Event) const;

    /** Hides the cursor and reads only the mouse's motion, or puts the cursor back where it was when the hold began */
    void ApplyHoldMouse(bool bHold);

private: // Variables
    /** How many windows are open; the platform layer runs while there is one */
    static int32 OpenCount;

    /** The platform's window; null until it opens */
    struct SDL_Window* Handle = nullptr;

    /** The listeners, in the order they were added */
    TArray<FEventListener> Listeners;

    /** The keys and text queued for the next PumpEvents, in the order they were queued */
    TArray<FQueuedInput> QueuedInputs;

    /** The id the next listener gets */
    uint32 NextListenerId = 1;

    /** True while the window reads only the mouse's motion */
    bool bHoldingMouse = false;

    /** True when the last ask was to hold the mouse */
    bool bHoldAsked = false;

    /** Where the cursor was when the mouse was held, in window points, to put it back there */
    FVector2 HoldPlace{};
};
