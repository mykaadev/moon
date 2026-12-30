#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Objects/MWindow.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"

#include <doctest/doctest.h>
#include <imgui.h>

// The UI in a window without a screen, with the widgets of a test in it
class MUITest final
{
public: // Functions
    /** Makes the UI, which shows what InContent draws */
    explicit MUITest(TFunction<void()> InContent) : Content(MoveTemp(InContent))
    {
        FWindowDesc Desc;
        Desc.Title = "UI test";
        Desc.bOffscreen = true;
        TResult<TUniquePtr<MWindow>> Created = MWindow::Create(Desc);
        if (Created.IsError())
        {
            MESSAGE("Offscreen window unavailable: ", Created.GetError().Message.GetCStr());
            return;
        }
        Window = Created.StealValue();
        TResult<TUniquePtr<MUIContext>> Made = MUIContext::Create(Settings, Panels, *Window);
        REQUIRE(Made.IsOk());
        UI = Made.StealValue();

        // A renderer says this once it draws; here the letters are only measured
        ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    }

    /** False without an offscreen window, where there is nothing to test */
    [[nodiscard]] bool IsValid() const { return UI.IsValid(); }

    /** Draws Frames frames */
    void Draw(int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            UI->BeginFrame(1.0f / 60.0f);
            LUILibrary::BeginFullWindow("Test");
            Content();
            LUILibrary::EndFullWindow();
            (void)UI->EndFrame();
        }
    }

    /** Presses Key, lets go, and draws until the widgets have followed */
    void Press(ImGuiKey Key)
    {
        ImGui::GetIO().AddKeyEvent(Key, true);
        Draw(1);
        ImGui::GetIO().AddKeyEvent(Key, false);
        Draw(3);
    }

private: // Variables
    /** Draws the widgets of the test */
    TFunction<void()> Content;

    /** The settings the UI reads */
    MSettingRegistry Settings;

    /** The panels of the UI: none */
    MUIPanelRegistry Panels;

    /** The window the UI belongs to */
    TUniquePtr<MWindow> Window;

    /** The UI; null without an offscreen window */
    TUniquePtr<MUIContext> UI;
};
