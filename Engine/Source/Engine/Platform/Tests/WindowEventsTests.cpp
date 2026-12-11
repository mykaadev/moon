#include "Platform/MWindow.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <doctest/doctest.h>

// Puts a user event with Code on the platform's queue
static void PushUserEvent(int32 Code)
{
    SDL_Event Event{};
    Event.type = SDL_EVENT_USER;
    Event.user.code = Code;
    REQUIRE(SDL_PushEvent(&Event));
}

TEST_CASE("A window hands each pumped event to its listeners, in the order they were added")
{
    TResult<TUniquePtr<MWindow>> Created = MWindow::Create({.Title = "Events", .bOffscreen = true});
    REQUIRE(Created.IsOk());
    MWindow& Window = *Created.GetValue();

    TArray<FString> Calls;
    Window.AddEventListener([&Calls](const SDL_Event& Event)
    {
        if (Event.type == SDL_EVENT_USER)
        {
            Calls.Add(FString::Format("First {}", Event.user.code));
        }
    });
    const uint32 Second = Window.AddEventListener([&Calls](const SDL_Event& Event)
    {
        if (Event.type == SDL_EVENT_USER)
        {
            Calls.Add(FString::Format("Second {}", Event.user.code));
        }
    });

    PushUserEvent(1);
    PushUserEvent(2);
    CHECK_FALSE(Window.PumpEvents());
    CHECK(Calls == TArray<FString>{"First 1", "Second 1", "First 2", "Second 2"});

    // A removed listener hears nothing more, and a quit event asks to close
    Calls.Clear();
    Window.RemoveEventListener(Second);
    PushUserEvent(3);
    SDL_Event Quit{};
    Quit.type = SDL_EVENT_QUIT;
    REQUIRE(SDL_PushEvent(&Quit));
    CHECK(Window.PumpEvents());
    CHECK(Calls == TArray<FString>{"First 3"});
}

TEST_CASE("A window hands out queued keys and text, in the order they were queued, at the next pump")
{
    TResult<TUniquePtr<MWindow>> Created = MWindow::Create({.Title = "Queued", .bOffscreen = true});
    REQUIRE(Created.IsOk());
    MWindow& Window = *Created.GetValue();

    TArray<FString> Calls;
    Window.AddEventListener([&Calls](const SDL_Event& Event)
    {
        if (Event.type == SDL_EVENT_KEY_DOWN || Event.type == SDL_EVENT_KEY_UP)
        {
            Calls.Add(FString::Format("{} {}", Event.key.down ? "Down" : "Up", SDL_GetScancodeName(Event.key.scancode)));
        }
        else if (Event.type == SDL_EVENT_TEXT_INPUT)
        {
            Calls.Add(FString::Format("Text {}", Event.text.text));
        }
    });

    CHECK(Window.QueueKey("W", true).IsOk());
    Window.QueueText("Probe");
    CHECK(Window.QueueKey("W", false).IsOk());
    CHECK(Window.QueueKey("NoSuchKey", true).IsError());
    CHECK(Calls.IsEmpty());
    CHECK_FALSE(Window.PumpEvents());
    CHECK(Calls == TArray<FString>{"Down W", "Text Probe", "Up W"});

    // Each queued input is handed out once
    Calls.Clear();
    CHECK_FALSE(Window.PumpEvents());
    CHECK(Calls.IsEmpty());
}
