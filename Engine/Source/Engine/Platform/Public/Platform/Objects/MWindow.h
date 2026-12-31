#pragma once

#include "Core/CoreMinimal.h"
#include "Platform/Types/PlatformTypes.h"

// A window of the program; the platform layer starts with the first and stops with the last
class MWindow final
{
public: // Functions
    /** Opens a window, starting the platform layer if needed; fails when there is no display */
    [[nodiscard]] static TResult<TUniquePtr<MWindow>> Create(const FWindowDesc& Desc);

    /** Closes the window, and stops the platform layer when it was the last one open */
    ~MWindow();

    MWindow(const MWindow&) = delete;
    MWindow& operator=(const MWindow&) = delete;

    /** The size of the window's drawable area, in pixels */
    [[nodiscard]] FVector2 GetSizeInPixels() const;

    /** The size of the window in points, the unit of the places of the mouse and of fingers */
    [[nodiscard]] FVector2 GetSizeInPoints() const;

    /** The part of the window, in points, that no notch covers and where the system reads no gestures; on most computers all of it */
    void GetSafeArea(FVector2& OutPosition, FVector2& OutSize) const;

    /** Gives the window the mode and the size of Settings, as far as they changed since the last call; call it between frames */
    void ApplySettings(const struct FWindowSettings& Settings);

    /** Shows a window that was opened hidden, in front of the others */
    void Show();

    /** True for a window opened hidden, until Show */
    [[nodiscard]] bool IsHidden() const;

    /** True while the window is minimized and shows nothing */
    [[nodiscard]] bool IsMinimized() const;

    /** True while the keyboard goes to this window */
    [[nodiscard]] bool HasFocus() const;

    /** Waits for the next platform event, at most for Seconds; PumpEvents then hands it out */
    void WaitForEvents(double Seconds) const;

    /** The UI's scale on this display, without pixel density; at least 1 */
    [[nodiscard]] float GetUIScale() const;

    /** Calls Listener with every platform event; returns the id that removes it */
    uint32 AddEventListener(TFunction<void(const union SDL_Event&)> Listener);

    /** Stops calling the listener that Id names, at once, even while an event is handed out */
    void RemoveEventListener(uint32 Id);

    /** Hands events to listeners, then applies the mouse hold; true when the user asked to close */
    [[nodiscard]] bool PumpEvents();

    /** Records whether the UI keeps the keyboard */
    void SetKeyboardTaken(bool bTaken) { bKeyboardTaken = bTaken; }

    /** True while the UI keeps the keyboard, such as while a text field is edited */
    [[nodiscard]] bool IsKeyboardTaken() const { return bKeyboardTaken; }

    /** The paths of the files and folders that the user dropped on the window since the last call */
    [[nodiscard]] TArray<FString> TakeDroppedFiles();

#if !ENGINE_BUILD_SHIPPING
    /** Queues a key press or release for the next PumpEvents, as in automated runs */
    [[nodiscard]] TResult<void> QueueKey(FStringView KeyName, bool bDown);

    /** Queues typed text for the next PumpEvents, as in automated runs */
    void QueueText(FStringView Text);

    /** Leaves all that is queued after it for one more PumpEvents, such as a press for when the UI saw the mouse arrive */
    void QueueWait();

    /** Queues a move of the mouse to Position, in window points; presses and the wheel then happen there */
    void QueueMousePosition(FVector2 Position);

    /** Queues a mouse button press or release */
    void QueueMouseButton(EMouseButton Button, bool bDown);

    /** Queues a mouse wheel turn, in notches away from the user */
    void QueueMouseWheel(float Notches);

    /** Queues mouse motion in pixels, which is all that a window that holds the mouse reads of it */
    void QueueMouseMotion(FVector2 Motion);

    /** Queues what the finger with the number Finger, from 1, does at Position, in window points */
    void QueueFinger(int32 Finger, EFingerStep Step, FVector2 Position);

    /** True from a queued press of any mouse button or finger until its queued release, as in a drag */
    [[nodiscard]] bool IsQueuedButtonHeld() const;

    /** Queues the release of each queued key, mouse button and finger that is still held */
    void QueueReleases();

    /** Queues the drop of the file at Path on the window for the next PumpEvents */
    void QueueDrop(FStringView Path);
#endif

    /** Asks to hold the mouse, hiding the cursor; applies as the next PumpEvents ends */
    void HoldMouse(bool bHold) { bHoldAsked = bHold; }

    /** True while the window reads only mouse motion with the cursor hidden */
    [[nodiscard]] bool IsHoldingMouse() const { return bHoldingMouse; }

    /** The platform's name of the video driver, such as "x11" or "offscreen" */
    [[nodiscard]] static FStringView GetVideoDriver();

    /** True on a video driver with no screen to show on, as in tests */
    [[nodiscard]] static bool IsHeadless();

    /** The platform's window, for code that talks to the platform directly */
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
    /** One thing queued for the next PumpEvents */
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

        /** The mouse's motion, in pixels; unset when it is none */
        TOptional<FVector2> Motion;

        /** The number of the finger, or 0 when it is none */
        int32 Finger = 0;

        /** Where the mouse or the finger is, in window points; unset for a button, which is where the mouse is */
        TOptional<FVector2> Place;

        /** True for a wait: what comes after it is left for the next PumpEvents */
        bool bWait = false;
    };
#endif

    /** Constructor */
    MWindow() = default;

    /** Calls every listener with Event, in the order they were added */
    void HandOut(const union SDL_Event& Event);

#if !ENGINE_BUILD_SHIPPING
    /** Queues the press or release Input, and keeps in mind what is held */
    void QueuePress(FQueuedInput Input);

    /** Hands out the queued keys and text, in the order they were queued */
    void HandOutQueued();

    /** Hands out the queued Input as the platform's event for it */
    void HandOutOne(const FQueuedInput& Input);
#endif

    /** Fills the display with the window, or gives it back the size and the place from before */
    void SetFullScreen(bool bInFullScreen);

    /** Gives the window this size in the middle of its display, or as much of it as the display has room for */
    void SetSize(int32 Width, int32 Height);

    /** Hides the cursor and reads only mouse motion, or puts the cursor back */
    void ApplyHoldMouse(bool bHold);

private: // Variables
    /** How many windows are open; the platform layer runs while there is one */
    static int32 OpenCount;

    /** The platform's window; null until it opens */
    struct SDL_Window* Handle = nullptr;

    /** True after SetFullScreen(true) */
    bool bFullScreen = false;

    /** The width that SetSize was last asked for; 0 before the first time */
    int32 AskedWidth = 0;

    /** The height that SetSize was last asked for; 0 before the first time */
    int32 AskedHeight = 0;

    /** The files dropped on the window, until they are taken */
    TArray<FString> DroppedFiles;

    /** The listeners, in the order they were added */
    TArray<FEventListener> Listeners;

#if !ENGINE_BUILD_SHIPPING
    /** The keys and text queued for the next PumpEvents, in the order they were queued */
    TArray<FQueuedInput> QueuedInputs;

    /** The presses that were queued and not let go of yet, in the order they were queued */
    TArray<FQueuedInput> HeldInputs;

    /** The platform's modifier flags of the queued Ctrl, Shift, Alt and Gui keys held now */
    uint16 QueuedModifiers = 0;

    /** Where the queued mouse is, in window points; unset until it moves */
    TOptional<FVector2> QueuedPlace;

    /** The queued fingers that are on the screen now */
    TArray<int32> QueuedFingers;
#endif

    /** The id the next listener gets */
    uint32 NextListenerId = 1;

    /** True while HandOut walks the listeners; removals then only clear the id */
    bool bHandingOut = false;

    /** True while the UI keeps the keyboard */
    bool bKeyboardTaken = false;

    /** True while the window reads only the mouse's motion */
    bool bHoldingMouse = false;

    /** True when the last ask was to hold the mouse */
    bool bHoldAsked = false;

    /** Where the cursor was when the mouse was held, in window points, to put it back there */
    FVector2 HoldPlace;
};
