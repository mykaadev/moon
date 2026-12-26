#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"

#include <doctest/doctest.h>
#include <imgui.h>

// A UI in a window without a screen, for a user with a settings folder
class MUserColorsTest final
{
public: // Functions
    /** Makes the folder and the UI */
    MUserColorsTest()
    {
        FWindowDesc Desc;
        Desc.Title = "Colors test";
        Desc.bOffscreen = true;
        TResult<TUniquePtr<MWindow>> Created = MWindow::Create(Desc);
        if (Created.IsError())
        {
            MESSAGE("Offscreen window unavailable: ", Created.GetError().Message.GetCStr());
            return;
        }
        Window = Created.StealValue();
        REQUIRE(Settings.LoadFile(ESettingLayer::User, LPathLibrary::Combine(Directory, "User.ini")).IsOk());
        Start();
    }

    ~MUserColorsTest()
    {
        UI.Reset();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
    }

    MUserColorsTest(const MUserColorsTest&) = delete;
    MUserColorsTest& operator=(const MUserColorsTest&) = delete;

    /** Starts the UI, which reads the colors */
    void Start()
    {
        TResult<TUniquePtr<MUIContext>> Made = MUIContext::Create(Settings, Panels, *Window);
        REQUIRE(Made.IsOk());
        UI = Made.StealValue();
        ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        Draw();
    }

    /** Draws a frame */
    void Draw() const
    {
        UI->BeginFrame();
        (void)UI->EndFrame();
    }

    /** Picks the accent Accent, as one frame of a drag in the color picker does */
    void Pick(FColor Accent) const
    {
        FUIColors Colors = UI->GetUserColors();
        Colors.Accent = Accent;
        UI->SetUserColors(Colors);
        Draw();
    }

    /** True when the colors have a file */
    [[nodiscard]] bool HasFile() const { return LFileSystemLibrary::IsFile(LPathLibrary::Combine(Directory, "Colors.ini")); }

public: // Variables
    /** The folder of the user's settings */
    FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonColorsTest-{}", FGuid::NewGuid()));

    /** The settings the UI reads */
    MSettingRegistry Settings;

    /** The panels of the UI: none */
    MUIPanelRegistry Panels;

    /** The window the UI belongs to */
    TUniquePtr<MWindow> Window;

    /** The UI; null without an offscreen window */
    TUniquePtr<MUIContext> UI;
};

TEST_CASE("User colors: a drag in the picker is saved once it settles")
{
    MUserColorsTest Test;
    if (!Test.UI.IsValid())
    {
        return;
    }
    Test.Pick(FColor::FromHex(0x102030));
    Test.Pick(FColor::FromHex(0x405060));
    CHECK_FALSE(Test.HasFile());
    LSystemLibrary::Sleep(1.1);
    Test.Draw();
    CHECK(Test.HasFile());
}

TEST_CASE("User colors: a color picked just before the program ends is there at the next start")
{
    MUserColorsTest Test;
    if (!Test.UI.IsValid())
    {
        return;
    }
    Test.Pick(FColor::FromHex(0x102030));
    CHECK_FALSE(Test.HasFile());
    Test.UI.Reset();
    CHECK(Test.HasFile());
    Test.Start();
    CHECK(Test.UI->GetUserColors().Accent == FColor::FromHex(0x102030));

    // The default colors need no file
    Test.UI->ResetUserColors();
    Test.UI.Reset();
    CHECK_FALSE(Test.HasFile());
}
