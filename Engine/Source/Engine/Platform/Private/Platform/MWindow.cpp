#include "Platform/MWindow.h"

#include <SDL3/SDL.h>

static constexpr FLogCategory LogWindow{"Window"};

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
    if (OpenCount == 0 && !SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        return MakeError("Cannot start SDL: {}.", SDL_GetError());
    }

    // From here on, the destructor stops the platform layer when no other window is open
    ++OpenCount;
    TUniquePtr<MWindow> Window(new MWindow());
    const SDL_WindowFlags Flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (Desc.bGpuSurface && !IsHeadless() ? SDL_WINDOW_VULKAN : 0);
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
    return {static_cast<float>(Width), static_cast<float>(Height)};
}

bool MWindow::IsMinimized() const
{
    return (SDL_GetWindowFlags(Handle) & SDL_WINDOW_MINIMIZED) != 0;
}

float MWindow::GetUIScale() const
{
    const float PixelDensity = FMath::Max(SDL_GetWindowPixelDensity(Handle), 1.0f);
    return FMath::Max(SDL_GetWindowDisplayScale(Handle) / PixelDensity, 1.0f);
}

uint32 MWindow::AddEventListener(TFunction<void(const SDL_Event&)> Listener)
{
    const uint32 Id = NextListenerId++;
    Listeners.Add({.Id = Id, .Call = MoveTemp(Listener)});
    return Id;
}

void MWindow::RemoveEventListener(uint32 Id)
{
    Listeners.RemoveAll([Id](const FEventListener& Listener)
    {
        return Listener.Id == Id;
    });
}

bool MWindow::PumpEvents()
{
    // The queued keys and text first, in the order they were queued, as events of this window
    const TArray<FQueuedInput> Queued = MoveTemp(QueuedInputs);
    QueuedInputs.Clear();
    for (const FQueuedInput& Input : Queued)
    {
        SDL_Event Made{};
        if (Input.Text.IsSet())
        {
            Made.type = SDL_EVENT_TEXT_INPUT;
            Made.text.windowID = SDL_GetWindowID(Handle);
            Made.text.text = Input.Text->GetCStr();
        }
        else
        {
            const SDL_Scancode Scancode = static_cast<SDL_Scancode>(Input.Scancode);
            Made.type = Input.bDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            Made.key.windowID = SDL_GetWindowID(Handle);
            Made.key.scancode = Scancode;
            Made.key.key = SDL_GetKeyFromScancode(Scancode, SDL_KMOD_NONE, false);
            Made.key.down = Input.bDown;
        }
        HandOut(Made);
    }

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

TResult<void> MWindow::QueueKey(FStringView KeyName, bool bDown)
{
    const SDL_Scancode Scancode = SDL_GetScancodeFromName(FString(KeyName).GetCStr());
    if (Scancode == SDL_SCANCODE_UNKNOWN)
    {
        return MakeError("There is no key named '{}'; keys are named such as W, Space or Return.", KeyName);
    }
    QueuedInputs.Add({.Text = {}, .Scancode = static_cast<uint32>(Scancode), .bDown = bDown});
    return {};
}

void MWindow::QueueText(FStringView Text)
{
    QueuedInputs.Add({.Text = FString(Text)});
}

void MWindow::HandOut(const SDL_Event& Event) const
{
    for (const FEventListener& Listener : Listeners)
    {
        Listener.Call(Event);
    }
}

void MWindow::ApplyHoldMouse(bool bHold)
{
    if (bHold == bHoldingMouse)
    {
        return;
    }

    // While the mouse is held, moving the cursor only stores where it is; the platform layer puts
    // the cursor there as the hold ends, so the stored place must be set before letting go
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
        FLog::Verbose(LogWindow, "The window cannot hold the mouse: {}", SDL_GetError());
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
