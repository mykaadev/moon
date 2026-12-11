#include "Input/MInput.h"
#include "Platform/MWindow.h"

#include <SDL3/SDL_events.h>
#include <doctest/doctest.h>

// Events the tests put on the platform's queue
class FTestInputEvents final
{
public: // Functions
    FTestInputEvents() = delete;

    /** Puts a press or release of the key with Scancode on the platform's queue; bRepeat marks a key repeat */
    static void PushKey(SDL_Scancode Scancode, bool bDown, bool bRepeat = false)
    {
        SDL_Event Event{};
        Event.type = bDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        Event.key.scancode = Scancode;
        Event.key.down = bDown;
        Event.key.repeat = bRepeat;
        REQUIRE(SDL_PushEvent(&Event));
    }

    /** Puts a press or release of the left mouse button on the platform's queue */
    static void PushLeftButton(bool bDown)
    {
        SDL_Event Event{};
        Event.type = bDown ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        Event.button.button = SDL_BUTTON_LEFT;
        Event.button.down = bDown;
        REQUIRE(SDL_PushEvent(&Event));
    }

    /** Puts a lost focus on the platform's queue */
    static void PushFocusLost()
    {
        SDL_Event Event{};
        Event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
        REQUIRE(SDL_PushEvent(&Event));
    }
};

TEST_CASE("While the UI keeps the keyboard, only tool keys and releases reach the input")
{
    TResult<TUniquePtr<MWindow>> Created = MWindow::Create({.Title = "Input", .bOffscreen = true});
    REQUIRE(Created.IsOk());
    MWindow& Window = *Created.GetValue();
    MInput Input;
    Input.ListenTo(Window, {EKey::F1});

    // The UI listener is not there; the test marks the keyboard as kept, as it would
    FTestInputEvents::PushKey(SDL_SCANCODE_W, true);
    CHECK_FALSE(Window.PumpEvents());
    REQUIRE(Input.IsKeyDown(EKey::W));

    Window.SetInputTaken(true, false);
    FTestInputEvents::PushKey(SDL_SCANCODE_A, true);
    FTestInputEvents::PushKey(SDL_SCANCODE_F1, true);
    FTestInputEvents::PushKey(SDL_SCANCODE_W, false);
    CHECK_FALSE(Window.PumpEvents());
    CHECK_FALSE(Input.IsKeyDown(EKey::A));
    CHECK(Input.IsKeyDown(EKey::F1));
    CHECK_FALSE(Input.IsKeyDown(EKey::W));
}

TEST_CASE("The input ignores key repeats, and clicks the UI keeps, but never a release")
{
    TResult<TUniquePtr<MWindow>> Created = MWindow::Create({.Title = "Input", .bOffscreen = true});
    REQUIRE(Created.IsOk());
    MWindow& Window = *Created.GetValue();
    MInput Input;
    Input.ListenTo(Window, {});

    FTestInputEvents::PushKey(SDL_SCANCODE_W, true, true);
    FTestInputEvents::PushLeftButton(true);
    CHECK_FALSE(Window.PumpEvents());
    CHECK_FALSE(Input.IsKeyDown(EKey::W));
    REQUIRE(Input.IsMouseButtonDown(EMouseButton::Left));

    Window.SetInputTaken(false, true);
    FTestInputEvents::PushLeftButton(false);
    CHECK_FALSE(Window.PumpEvents());
    CHECK_FALSE(Input.IsMouseButtonDown(EMouseButton::Left));
    FTestInputEvents::PushLeftButton(true);
    CHECK_FALSE(Window.PumpEvents());
    CHECK_FALSE(Input.IsMouseButtonDown(EMouseButton::Left));
}

TEST_CASE("A lost focus releases every key and lets the window's mouse go after the pump")
{
    TResult<TUniquePtr<MWindow>> Created = MWindow::Create({.Title = "Input", .bOffscreen = true});
    REQUIRE(Created.IsOk());
    MWindow& Window = *Created.GetValue();
    MInput Input;
    Input.ListenTo(Window, {});

    Input.CaptureMouse();
    Input.BeginFrame();
    FTestInputEvents::PushKey(SDL_SCANCODE_W, true);
    CHECK_FALSE(Window.PumpEvents());
    REQUIRE(Window.IsHoldingMouse());
    REQUIRE(Input.IsKeyDown(EKey::W));

    Input.CaptureMouse();
    Input.BeginFrame();
    FTestInputEvents::PushFocusLost();
    CHECK_FALSE(Window.PumpEvents());
    CHECK_FALSE(Input.IsKeyDown(EKey::W));
    CHECK_FALSE(Input.IsMouseCaptured());
    CHECK_FALSE(Window.IsHoldingMouse());
}

TEST_CASE("An input that is destroyed stops listening to its window")
{
    TResult<TUniquePtr<MWindow>> Created = MWindow::Create({.Title = "Input", .bOffscreen = true});
    REQUIRE(Created.IsOk());
    MWindow& Window = *Created.GetValue();
    {
        MInput Input;
        Input.ListenTo(Window, {});
    }
    FTestInputEvents::PushKey(SDL_SCANCODE_W, true);
    CHECK_FALSE(Window.PumpEvents());
}
