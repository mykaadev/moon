#include "Platform/Data/FWindowSettings.h"
#include "Platform/MWindow.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

// A window on the display of the driver without a screen, which is 1024x768 with no borders
class MWindowTest final
{
public: // Functions
    /** Opens the window */
    MWindowTest()
    {
        FWindowDesc Desc;
        Desc.Title = "Window test";
        Desc.Width = 800;
        Desc.Height = 600;
        Desc.bOffscreen = true;
        TResult<TUniquePtr<MWindow>> Created = MWindow::Create(Desc);
        if (Created.IsError())
        {
            MESSAGE("Offscreen window unavailable: ", Created.GetError().Message.GetCStr());
            return;
        }
        Window = Created.StealValue();
    }

    /** Gives the window these settings; true when it then has the size Width x Height */
    [[nodiscard]] bool Gives(EWindowMode Mode, int32 SettingWidth, int32 SettingHeight, float Width, float Height)
    {
        FWindowSettings Settings;
        Settings.Mode = Mode;
        Settings.Width = SettingWidth;
        Settings.Height = SettingHeight;
        Window->ApplySettings(Settings);
        CAPTURE(Window->GetSizeInPixels().X);
        CAPTURE(Window->GetSizeInPixels().Y);
        return Window->GetSizeInPixels() == FVector2(Width, Height);
    }

public: // Variables
    /** The window; null when there is none */
    TUniquePtr<MWindow> Window;
};

TEST_CASE("A window takes the size of its settings, and no more than its display has")
{
    MWindowTest Test;
    if (!Test.Window.IsValid())
    {
        return;
    }
    CHECK(Test.Gives(EWindowMode::Windowed, 640, 480, 640.0f, 480.0f));
    CHECK(Test.Gives(EWindowMode::Windowed, 1920, 480, 1024.0f, 480.0f));
    CHECK(Test.Gives(EWindowMode::Windowed, 5000, 5000, 1024.0f, 768.0f));
    CHECK(Test.Gives(EWindowMode::Windowed, 640, 480, 640.0f, 480.0f));
}

TEST_CASE("A window that leaves full screen has the size from before, or the one that was set meanwhile")
{
    MWindowTest Test;
    if (!Test.Window.IsValid())
    {
        return;
    }
    CHECK(Test.Gives(EWindowMode::BorderlessFullScreen, 640, 480, 1024.0f, 768.0f));
    CHECK(Test.Gives(EWindowMode::Windowed, 640, 480, 640.0f, 480.0f));

    // The user drags the window to another size, which is the size from before
    REQUIRE(SDL_SetWindowSize(Test.Window->GetPlatformHandle(), 700, 500));
    CHECK(Test.Gives(EWindowMode::Windowed, 640, 480, 700.0f, 500.0f));
    CHECK(Test.Gives(EWindowMode::BorderlessFullScreen, 640, 480, 1024.0f, 768.0f));
    CHECK(Test.Gives(EWindowMode::Windowed, 640, 480, 700.0f, 500.0f));

    CHECK(Test.Gives(EWindowMode::BorderlessFullScreen, 640, 480, 1024.0f, 768.0f));
    CHECK(Test.Gives(EWindowMode::BorderlessFullScreen, 800, 600, 1024.0f, 768.0f));
    CHECK(Test.Gives(EWindowMode::Windowed, 800, 600, 800.0f, 600.0f));
}
