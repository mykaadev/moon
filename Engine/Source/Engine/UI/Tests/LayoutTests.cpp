#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "MUITest.h"
#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Types/FUILayout.h"

#include <imgui_internal.h>

TEST_CASE("Layouts: a maximized panel is saved at the size it goes back to, also when its tool ended before the UI")
{
    FWindowDesc Desc;
    Desc.Title = "Layout test";
    Desc.bOffscreen = true;
    const TResult<TUniquePtr<MWindow>> Window = MWindow::Create(Desc);
    if (Window.IsError())
    {
        MESSAGE("Offscreen window unavailable: ", Window.GetError().Message.GetCStr());
        return;
    }
    MSettingRegistry Settings;
    MUIPanelRegistry Panels;
    static constexpr FName Id = FName("Test.Notes");
    FUIPanelDesc Notes(Id, "Notes");
    Notes.DefaultDock = EUIDock::Floating;
    Notes.bOpenByDefault = true;
    Panels.Register(Notes);
    TResult<TUniquePtr<MUIContext>> Made = MUIContext::Create(Settings, Panels, *Window.GetValue());
    REQUIRE(Made.IsOk());
    TUniquePtr<MUIContext> UI = Made.StealValue();
    ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    const FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonLayoutTest-{}", FGuid::NewGuid()));
    const FString File = LPathLibrary::Combine(Directory, "Test.ini");
    REQUIRE(UI->SetSettingsFile(File).IsOk());
    const auto Draw = [&UI](int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            UI->BeginFrame(1.0f / 60.0f);
            (void)UI->EndFrame();
        }
    };
    Draw(4);
    const ImGuiWindow* const Panel = ImGui::FindWindowByName("Notes###Test.Notes");
    REQUIRE(Panel != nullptr);
    const float Width = Panel->SizeFull.x;

    // A double click on its title bar fills the window with it
    const ImVec2 Title = Panel->TitleBarRect().GetCenter();
    UI->AddMousePosition(FVector2(Title.x, Title.y));
    Draw(2);
    for (const bool bDown : {true, false, true, false})
    {
        UI->AddMouseButton(false, bDown);
        Draw(1);
    }
    Draw(3);
    REQUIRE(Panel->SizeFull.x > Width);

    Panels.Unregister(Id);
    const float Scale = UI->GetScale();
    UI.Reset();
    const TResult<FUILayout> Saved = LUILayoutsLibrary::ReadFile(File);
    (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
    REQUIRE(Saved.IsOk());
    REQUIRE(Saved->Floating.Num() == 1);
    CHECK(Saved->Floating[0].Panel == "Test.Notes");
    CHECK(Saved->Floating[0].Size.X == doctest::Approx(Width / Scale));
}
