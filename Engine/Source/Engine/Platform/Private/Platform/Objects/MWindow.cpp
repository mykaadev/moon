#include "Platform/Objects/MWindow.h"

#include "Platform/Types/FWindowSettings.h"

#include <SDL3/SDL.h>

static constexpr FLogCategory LogWindow = FLogCategory("Window");

// Video drivers with no screen to show on, as in tests
static constexpr FStringView HeadlessDrivers[] = {"offscreen", "dummy"};

int32 MWindow::OpenCount = 0;

TResult<TUniquePtr<MWindow>> MWindow::Create(const FWindowDesc& Desc)
{
    if (Desc.bOffscreen)
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    }

    // Held mouse motion gets the system's mouse speed, so it moves as far as the free cursor would
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, "1");

    // A finger is a finger: the platform would also tell of the first one as if it were the mouse
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    if (OpenCount == 0 && !SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        return MakeError("Cannot start SDL: {}.", SDL_GetError());
    }

    // From here on, the destructor stops the platform layer when no other window is open
    ++OpenCount;
    TUniquePtr<MWindow> Window(new MWindow());
    const SDL_WindowFlags Flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (Desc.bGpuSurface && !IsHeadless() ? SDL_WINDOW_VULKAN : 0)
        | (Desc.bHidden ? SDL_WINDOW_HIDDEN : 0);
    Window->Handle = SDL_CreateWindow(Desc.Title.GetCStr(), Desc.Width, Desc.Height, Flags);
    if (Window->Handle == nullptr)
    {
        return MakeError("Cannot create the window: {}.", SDL_GetError());
    }
    return Window;
}

MWindow::~MWindow()
{
    if (Handle != nullptr)
    {
        SDL_DestroyWindow(Handle);
    }
    --OpenCount;
    if (OpenCount == 0)
    {
        SDL_Quit();
    }
}

FVector2 MWindow::GetSizeInPixels() const
{
    int Width = 0;
    int Height = 0;
    SDL_GetWindowSizeInPixels(Handle, &Width, &Height);
    return FVector2(static_cast<float>(Width), static_cast<float>(Height));
}

FVector2 MWindow::GetSizeInPoints() const
{
    int Width = 0;
    int Height = 0;
    SDL_GetWindowSize(Handle, &Width, &Height);
    return FVector2(static_cast<float>(Width), static_cast<float>(Height));
}

void MWindow::GetSafeArea(FVector2& OutPosition, FVector2& OutSize) const
{
    SDL_Rect Area;
    if (!SDL_GetWindowSafeArea(Handle, &Area))
    {
        OutPosition = FVector2::Zero();
        OutSize = GetSizeInPoints();
        return;
    }
    OutPosition = FVector2(static_cast<float>(Area.x), static_cast<float>(Area.y));
    OutSize = FVector2(static_cast<float>(Area.w), static_cast<float>(Area.h));
}

void MWindow::ApplySettings(const FWindowSettings& Settings)
{
    // The system takes no size while the window is full screen: a new one waits until it is not
    const bool bWantsFullScreen = Settings.Mode == EWindowMode::BorderlessFullScreen;
    if (bFullScreen && !bWantsFullScreen)
    {
        SetFullScreen(false);
    }
    if (!bFullScreen && (Settings.Width != AskedWidth || Settings.Height != AskedHeight))
    {
        SetSize(Settings.Width, Settings.Height);
    }
    if (!bFullScreen && bWantsFullScreen)
    {
        SetFullScreen(true);
    }
}

void MWindow::SetFullScreen(bool bInFullScreen)
{
    bFullScreen = bInFullScreen;
    if (!SDL_SetWindowFullscreen(Handle, bFullScreen))
    {
        LLogLibrary::Warning(LogWindow, "The window cannot {} full screen: {}.", bFullScreen ? "become" : "leave", SDL_GetError());
    }

    // Some systems answer later, and a size only counts after that
    SDL_SyncWindow(Handle);
}

void MWindow::SetSize(int32 Width, int32 Height)
{
    AskedWidth = Width;
    AskedHeight = Height;
    if ((SDL_GetWindowFlags(Handle) & SDL_WINDOW_MAXIMIZED) != 0)
    {
        SDL_RestoreWindow(Handle);
        SDL_SyncWindow(Handle);
    }

    // The title bar and the borders need room too; a system that does not tell their size has none
    SDL_Rect Room;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(Handle), &Room))
    {
        LLogLibrary::Warning(LogWindow, "The window cannot change its size: {}.", SDL_GetError());
        return;
    }
    int Top = 0;
    int Left = 0;
    int Bottom = 0;
    int Right = 0;
    SDL_GetWindowBordersSize(Handle, &Top, &Left, &Bottom, &Right);
    Width = LMathLibrary::Clamp(Width, 1, LMathLibrary::Max(Room.w - Left - Right, 1));
    Height = LMathLibrary::Clamp(Height, 1, LMathLibrary::Max(Room.h - Top - Bottom, 1));

    // A window that has the size already stays where it is
    int OldWidth = 0;
    int OldHeight = 0;
    SDL_GetWindowSize(Handle, &OldWidth, &OldHeight);
    if (Width == OldWidth && Height == OldHeight)
    {
        return;
    }
    if (!SDL_SetWindowSize(Handle, Width, Height))
    {
        LLogLibrary::Warning(LogWindow, "The window cannot change its size: {}.", SDL_GetError());
        return;
    }

    // Not every system lets a program place its window, and there the system chooses
    SDL_SetWindowPosition(Handle, Room.x + Left + (Room.w - Left - Right - Width) / 2, Room.y + Top + (Room.h - Top - Bottom - Height) / 2);
}

void MWindow::Show()
{
    SDL_ShowWindow(Handle);
    SDL_RaiseWindow(Handle);
}

bool MWindow::IsHidden() const
{
    return (SDL_GetWindowFlags(Handle) & SDL_WINDOW_HIDDEN) != 0;
}

bool MWindow::IsMinimized() const
{
    return (SDL_GetWindowFlags(Handle) & SDL_WINDOW_MINIMIZED) != 0;
}

bool MWindow::HasFocus() const
{
    return (SDL_GetWindowFlags(Handle) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

void MWindow::WaitForEvents(double Seconds) const
{
    SDL_WaitEventTimeout(nullptr, static_cast<Sint32>(Seconds * 1000.0));
}

float MWindow::GetUIScale() const
{
    const float PixelDensity = LMathLibrary::Max(SDL_GetWindowPixelDensity(Handle), 1.0f);
    return LMathLibrary::Max(SDL_GetWindowDisplayScale(Handle) / PixelDensity, 1.0f);
}

uint32 MWindow::AddEventListener(TFunction<void(const SDL_Event&)> Listener)
{
    const uint32 Id = NextListenerId++;
    FEventListener Entry;
    Entry.Id = Id;
    Entry.Call = MoveTemp(Listener);
    Listeners.Add(MoveTemp(Entry));
    return Id;
}

void MWindow::RemoveEventListener(uint32 Id)
{
    // During a walk the entry stays, so the walk's places hold; the walk drops it when it ends
    if (bHandingOut)
    {
        for (FEventListener& Listener : Listeners)
        {
            if (Listener.Id == Id)
            {
                Listener.Id = 0;
            }
        }
        return;
    }
    Listeners.RemoveAll([Id](const FEventListener& Listener)
    {
        return Listener.Id == Id;
    });
}

bool MWindow::PumpEvents()
{
#if !ENGINE_BUILD_SHIPPING
    HandOutQueued();
#endif

    bool bCloseRequested = false;
    SDL_Event Event;
    while (SDL_PollEvent(&Event))
    {
        bCloseRequested |= Event.type == SDL_EVENT_QUIT;
        HandOut(Event);
    }

    // After the events, so switching the mouse mode drops no motion this frame has already read
    ApplyHoldMouse(bHoldAsked);
    return bCloseRequested;
}

TArray<FString> MWindow::TakeDroppedFiles()
{
    TArray<FString> Taken = MoveTemp(DroppedFiles);
    DroppedFiles.Clear();
    return Taken;
}

#if !ENGINE_BUILD_SHIPPING
TResult<void> MWindow::QueueKey(FStringView KeyName, bool bDown)
{
    const SDL_Scancode Scancode = SDL_GetScancodeFromName(FString(KeyName).GetCStr());
    if (Scancode == SDL_SCANCODE_UNKNOWN)
    {
        return MakeError("There is no key named '{}'; keys are named such as W, Space or Return.", KeyName);
    }
    FQueuedInput Input;
    Input.Scancode = static_cast<uint32>(Scancode);
    Input.bDown = bDown;
    QueuePress(MoveTemp(Input));
    return {};
}

void MWindow::QueueText(FStringView Text)
{
    FQueuedInput Input;
    Input.Text = FString(Text);
    QueuedInputs.Add(MoveTemp(Input));
}

void MWindow::QueueWait()
{
    FQueuedInput Input;
    Input.bWait = true;
    QueuedInputs.Add(MoveTemp(Input));
}

void MWindow::QueueMousePosition(FVector2 Position)
{
    FQueuedInput Input;
    Input.Place = Position;
    QueuedInputs.Add(MoveTemp(Input));
}

void MWindow::QueueFinger(int32 Finger, EFingerStep Step, FVector2 Position)
{
    FQueuedInput Input;
    Input.Finger = Finger;
    Input.Place = Position;
    Input.bDown = Step != EFingerStep::Up;
    QueuePress(MoveTemp(Input));
}

void MWindow::QueueMouseButton(EMouseButton Button, bool bDown)
{
    // The platform's number of each button, in the order of EMouseButton
    static constexpr uint8 Numbers[] = {
        SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE, SDL_BUTTON_X1, SDL_BUTTON_X2};
    FQueuedInput Input;
    Input.MouseButton = Numbers[static_cast<int32>(Button)];
    Input.bDown = bDown;
    QueuePress(MoveTemp(Input));
}

void MWindow::QueuePress(FQueuedInput Input)
{
    const int32 Held = HeldInputs.IndexOfByPredicate([&Input](const FQueuedInput& Other)
    {
        return Other.Scancode == Input.Scancode && Other.MouseButton == Input.MouseButton && Other.Finger == Input.Finger;
    });
    if (Input.bDown && Held == IndexNone)
    {
        HeldInputs.Add(Input);
    }
    else if (Input.bDown)
    {
        HeldInputs[Held].Place = Input.Place;
    }
    else if (!Input.bDown && Held != IndexNone)
    {
        HeldInputs.RemoveAt(Held);
    }
    QueuedInputs.Add(MoveTemp(Input));
}

bool MWindow::IsQueuedButtonHeld() const
{
    return HeldInputs.ContainsByPredicate([](const FQueuedInput& Input)
    {
        return Input.MouseButton != 0 || Input.Finger != 0;
    });
}

void MWindow::QueueReleases()
{
    // The last one pressed goes first, as in Ctrl S
    while (!HeldInputs.IsEmpty())
    {
        FQueuedInput Input = HeldInputs.Last();
        Input.bDown = false;
        QueuePress(MoveTemp(Input));
    }
}

void MWindow::QueueMouseWheel(float Notches)
{
    FQueuedInput Input;
    Input.Wheel = Notches;
    QueuedInputs.Add(MoveTemp(Input));
}

void MWindow::QueueMouseMotion(FVector2 Motion)
{
    FQueuedInput Input;
    Input.Motion = Motion;
    QueuedInputs.Add(MoveTemp(Input));
}

void MWindow::QueueDrop(FStringView Path)
{
    FQueuedInput Input;
    Input.Dropped = FString(Path);
    QueuedInputs.Add(MoveTemp(Input));
}

void MWindow::HandOutQueued()
{
    TArray<FQueuedInput> Queued = MoveTemp(QueuedInputs);
    QueuedInputs.Clear();
    for (int32 Index = 0; Index < Queued.Num(); ++Index)
    {
        if (!Queued[Index].bWait)
        {
            HandOutOne(Queued[Index]);
            continue;
        }
        for (int32 Left = Index + 1; Left < Queued.Num(); ++Left)
        {
            QueuedInputs.Add(MoveTemp(Queued[Left]));
        }
        return;
    }
}

void MWindow::HandOutOne(const FQueuedInput& Input)
{
    // The modifier flag of each modifier key, so a queued Ctrl held down makes the next S a Ctrl+S
    static constexpr struct
    {
        SDL_Scancode Scancode;
        SDL_Keymod Modifier;
    } ModifierKeys[] = {
        {SDL_SCANCODE_LCTRL, SDL_KMOD_LCTRL},
        {SDL_SCANCODE_RCTRL, SDL_KMOD_RCTRL},
        {SDL_SCANCODE_LSHIFT, SDL_KMOD_LSHIFT},
        {SDL_SCANCODE_RSHIFT, SDL_KMOD_RSHIFT},
        {SDL_SCANCODE_LALT, SDL_KMOD_LALT},
        {SDL_SCANCODE_RALT, SDL_KMOD_RALT},
        {SDL_SCANCODE_LGUI, SDL_KMOD_LGUI},
        {SDL_SCANCODE_RGUI, SDL_KMOD_RGUI},
    };
    const SDL_WindowID WindowId = SDL_GetWindowID(Handle);
    const FVector2 Mouse = QueuedPlace.IsSet() ? *QueuedPlace : FVector2::Zero();
    SDL_Event Made;
    SDL_zero(Made);
    if (Input.Text.IsSet())
    {
        Made.type = SDL_EVENT_TEXT_INPUT;
        Made.text.windowID = WindowId;
        Made.text.text = Input.Text->GetCStr();
    }
    else if (Input.MouseButton != 0)
    {
        Made.type = Input.bDown ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        Made.button.windowID = WindowId;
        Made.button.button = Input.MouseButton;
        Made.button.down = Input.bDown;
        Made.button.clicks = 1;
        Made.button.x = Mouse.X;
        Made.button.y = Mouse.Y;
    }
    else if (Input.Wheel.IsSet())
    {
        Made.type = SDL_EVENT_MOUSE_WHEEL;
        Made.wheel.windowID = WindowId;
        Made.wheel.y = Input.Wheel.GetValue();
        Made.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
        Made.wheel.mouse_x = Mouse.X;
        Made.wheel.mouse_y = Mouse.Y;
    }
    else if (Input.Motion.IsSet())
    {
        Made.type = SDL_EVENT_MOUSE_MOTION;
        Made.motion.windowID = WindowId;
        Made.motion.x = Mouse.X;
        Made.motion.y = Mouse.Y;
        Made.motion.xrel = Input.Motion->X;
        Made.motion.yrel = Input.Motion->Y;
    }
    else if (Input.Finger != 0)
    {
        // The platform tells the places of fingers in parts of the window. One that is down already moves
        const FVector2 Size = GetSizeInPoints();
        const bool bWasDown = QueuedFingers.Contains(Input.Finger);
        Made.type = !Input.bDown ? SDL_EVENT_FINGER_UP : (bWasDown ? SDL_EVENT_FINGER_MOTION : SDL_EVENT_FINGER_DOWN);
        Made.tfinger.windowID = WindowId;
        Made.tfinger.touchID = 1;
        Made.tfinger.fingerID = static_cast<SDL_FingerID>(Input.Finger);
        Made.tfinger.x = Input.Place->X / LMathLibrary::Max(Size.X, 1.0f);
        Made.tfinger.y = Input.Place->Y / LMathLibrary::Max(Size.Y, 1.0f);
        Made.tfinger.pressure = Input.bDown ? 1.0f : 0.0f;
        QueuedFingers.Remove(Input.Finger);
        if (Input.bDown)
        {
            QueuedFingers.Add(Input.Finger);
        }
    }
    else if (Input.Place.IsSet())
    {
        Made.type = SDL_EVENT_MOUSE_MOTION;
        Made.motion.windowID = WindowId;
        Made.motion.x = Input.Place->X;
        Made.motion.y = Input.Place->Y;
        Made.motion.xrel = QueuedPlace.IsSet() ? Input.Place->X - Mouse.X : 0.0f;
        Made.motion.yrel = QueuedPlace.IsSet() ? Input.Place->Y - Mouse.Y : 0.0f;
        QueuedPlace = Input.Place;
    }
    else if (Input.Dropped.IsSet())
    {
        Made.type = SDL_EVENT_DROP_FILE;
        Made.drop.windowID = WindowId;
        Made.drop.data = Input.Dropped->GetCStr();
    }
    else
    {
        const SDL_Scancode Scancode = static_cast<SDL_Scancode>(Input.Scancode);
        for (const auto& Key : ModifierKeys)
        {
            if (Key.Scancode == Scancode)
            {
                QueuedModifiers = Input.bDown ? (QueuedModifiers | Key.Modifier) : (QueuedModifiers & ~Key.Modifier);
            }
        }
        Made.type = Input.bDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        Made.key.windowID = WindowId;
        Made.key.scancode = Scancode;
        Made.key.mod = QueuedModifiers;
        Made.key.key = SDL_GetKeyFromScancode(Scancode, QueuedModifiers, true);
        Made.key.down = Input.bDown;
    }
    HandOut(Made);
}
#endif

void MWindow::HandOut(const SDL_Event& Event)
{
    if (Event.type == SDL_EVENT_DROP_FILE && Event.drop.data != nullptr)
    {
        DroppedFiles.Add(FString(Event.drop.data));
    }

    // Walks listeners by place up to the starting count, on a copy as adding may move the array
    bHandingOut = true;
    const int32 Count = Listeners.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Listeners[Index].Id != 0)
        {
            const TFunction<void(const SDL_Event&)> Call = Listeners[Index].Call;
            Call(Event);
        }
    }
    bHandingOut = false;
    Listeners.RemoveAll([](const FEventListener& Listener)
    {
        return Listener.Id == 0;
    });
}

void MWindow::ApplyHoldMouse(bool bHold)
{
    if (bHold == bHoldingMouse)
    {
        return;
    }

    // While held, cursor moves are stored; the stored place must be set before letting go
    if (bHold)
    {
        SDL_GetMouseState(&HoldPlace.X, &HoldPlace.Y);
    }
    else
    {
        SDL_WarpMouseInWindow(Handle, HoldPlace.X, HoldPlace.Y);
    }
    if (!SDL_SetWindowRelativeMouseMode(Handle, bHold))
    {
        LLogLibrary::Verbose(LogWindow, "The window cannot hold the mouse: {}", SDL_GetError());
    }
    bHoldingMouse = bHold;
}

FStringView MWindow::GetVideoDriver()
{
    const char* const Driver = SDL_GetCurrentVideoDriver();
    return Driver != nullptr ? FStringView(Driver) : FStringView("unknown");
}

bool MWindow::IsHeadless()
{
    for (const FStringView Headless : HeadlessDrivers)
    {
        if (GetVideoDriver() == Headless)
        {
            return true;
        }
    }
    return false;
}
