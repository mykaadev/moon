#pragma once

#include "CoreMinimal.h"
#include "Platform/PlatformTypes.h"

// A window of the program and the platform layer under it, which starts with the first window and
// stops when the last one closes; devices opened through the layer, such as gamepads, must be
// closed before that. The window is resizable and sharp on high-density displays. Each frame it
// hands the platform's events to its listeners, such as the UI and the input
//
//     FWindowDesc Desc;
//     Desc.Title = "Playground";
//     Desc.bGpuSurface = true;
//     TResult<TUniquePtr<MWindow>> Window = MWindow::Create(Desc);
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

    /** Shows a window that was opened hidden, in front of the others */
    void Show();

    /** True for a window opened hidden, until Show */
    [[nodiscard]] bool IsHidden() const;

    /** True while the window is minimized and shows nothing */
    [[nodiscard]] bool IsMinimized() const;

    /** The UI's scale on this display: its content scale without its pixel density, which the renderer already applies; at least 1 */
    [[nodiscard]] float GetUIScale() const;

    /** Calls Listener with every platform event, such as a key, a click or a gamepad that connects, after the listeners added before it. Returns the id that removes it. A listener added while an event is handed out hears from the next event on */
    uint32 AddEventListener(TFunction<void(const union SDL_Event&)> Listener);

    /** Stops calling the listener that Id names, at once, even while an event is handed out */
    void RemoveEventListener(uint32 Id);

    /** Hands every waiting platform event to the listeners, then holds or lets go of the mouse as last asked. Returns true when the user asked to close the program */
    [[nodiscard]] bool PumpEvents();

    /** Records whether the UI keeps the keyboard and the mouse, so the other listeners can skip presses meant for it */
    void SetInputTaken(bool bKeyboard, bool bMouse)
    {
        bKeyboardTaken = bKeyboard;
        bMouseTaken = bMouse;
    }

    /** True while the UI keeps the keyboard, such as while a text field is edited */
    [[nodiscard]] bool IsKeyboardTaken() const { return bKeyboardTaken; }

    /** True while the UI keeps the mouse, such as while it hovers a panel */
    [[nodiscard]] bool IsMouseTaken() const { return bMouseTaken; }

    /** The paths of the files and folders that the user dropped on the window since the last call */
    [[nodiscard]] TArray<FString> TakeDroppedFiles();

#if !ENGINE_BUILD_SHIPPING
    /** Queues a key press or release, as a hand would make it, for the next PumpEvents, which hands it out before the platform's events, as in automated runs. KeyName is the platform's name of the key, such as "W" or "Return". A held Ctrl, Shift, Alt or Gui key modifies the keys queued after it */
    [[nodiscard]] TResult<void> QueueKey(FStringView KeyName, bool bDown);

    /** Queues typed text, as a hand would type it into the field being edited, for the next PumpEvents, as in automated runs */
    void QueueText(FStringView Text);

    /** Queues a press or release of a mouse button where the mouse is, as a hand would make it, for the PumpEvents after
     *  the next one, as in automated runs: the mouse rests in its place for a frame first, as a widget under others only
     *  takes a press then */
    void QueueMouseButton(EMouseButton Button, bool bDown);

    /** Queues a turn of the wheel where the mouse is, in notches away from the user, as QueueMouseButton queues a press */
    void QueueMouseWheel(float Notches);

    /** Queues the drop of the file at Path on the window, as a hand would drop it, for the next PumpEvents, as in automated runs */
    void QueueDrop(FStringView Path);
#endif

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

#if !ENGINE_BUILD_SHIPPING
    /** A key, text or a dropped file queued for the next PumpEvents */
    struct FQueuedInput final
    {
        /** The typed text; unset for a key */
        TOptional<FString> Text;

        /** The path of the dropped file; unset for a key or text */
        TOptional<FString> Dropped;

        /** The key's platform scancode, a physical key position */
        uint32 Scancode = 0;

        /** True for a press, false for a release */
        bool bDown = false;

        /** The platform's number of the mouse button, or 0 when it is none */
        uint8 MouseButton = 0;

        /** The wheel's turn, in notches; unset when it is none */
        TOptional<float> Wheel;

        /** True to leave it and all after it for the PumpEvents after the next one */
        bool bWaits = false;
    };
#endif

    /** Constructor */
    MWindow() = default;

    /** Calls every listener with Event, in the order they were added */
    void HandOut(const union SDL_Event& Event);

#if !ENGINE_BUILD_SHIPPING
    /** Hands out the queued keys and text, in the order they were queued */
    void HandOutQueued();
#endif

    /** Hides the cursor and reads only the mouse's motion, or puts the cursor back where it was when the hold began */
    void ApplyHoldMouse(bool bHold);

private: // Variables
    /** How many windows are open; the platform layer runs while there is one */
    static int32 OpenCount;

    /** The platform's window; null until it opens */
    struct SDL_Window* Handle = nullptr;

    /** The files dropped on the window, until they are taken */
    TArray<FString> DroppedFiles;

    /** The listeners, in the order they were added */
    TArray<FEventListener> Listeners;

#if !ENGINE_BUILD_SHIPPING
    /** The keys and text queued for the next PumpEvents, in the order they were queued */
    TArray<FQueuedInput> QueuedInputs;

    /** The platform's modifier flags of the queued Ctrl, Shift, Alt and Gui keys held now */
    uint16 QueuedModifiers = 0;
#endif

    /** The id the next listener gets */
    uint32 NextListenerId = 1;

    /** True while HandOut walks the listeners; removals then only clear the id, and the walk drops them after */
    bool bHandingOut = false;

    /** True while the UI keeps the keyboard */
    bool bKeyboardTaken = false;

    /** True while the UI keeps the mouse */
    bool bMouseTaken = false;

    /** True while the window reads only the mouse's motion */
    bool bHoldingMouse = false;

    /** True when the last ask was to hold the mouse */
    bool bHoldAsked = false;

    /** Where the cursor was when the mouse was held, in window points, to put it back there */
    FVector2 HoldPlace;
};
