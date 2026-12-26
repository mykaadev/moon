#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FGuid.h"
#include "MUITest.h"
#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Types/FUILayout.h"

#include <imgui_internal.h>

TEST_CASE("A dialog with long words opens in the middle of the window")
{
    ImVec2 Middle;
    float Width = 0.0f;
    float Wanted = 0.0f;
    bool bOpen = true;
    MUITest Test([&]()
    {
        if (bOpen)
        {
            LUILibrary::OpenConfirm("Test.Long");
            bOpen = false;
        }
        if (LUILibrary::BeginDialog("Test.Long", "Long"))
        {
            LUILibrary::TextWrapped("Pick a language, or write its code. It gets a file in the project's Content folder, which you can share with a translator.");
            (void)LUILibrary::DialogButtons("Add", EUIButton::Primary);
            const ImVec2 Corner = ImGui::GetWindowPos();
            const ImVec2 Size = ImGui::GetWindowSize();
            Middle = ImVec2(Corner.x + Size.x * 0.5f, Corner.y + Size.y * 0.5f);
            Width = ImGui::GetContentRegionAvail().x;
            Wanted = LUILibrary::GetDialogWidth();
            LUILibrary::EndDialog();
        }
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(6);
    const ImVec2 Center = ImGui::GetMainViewport()->GetCenter();
    CHECK(LMathLibrary::Abs(Middle.x - Center.x) <= 1.0f);
    CHECK(LMathLibrary::Abs(Middle.y - Center.y) <= 1.0f);
    CHECK(LMathLibrary::Abs(Width - Wanted) <= 1.0f);
}

TEST_CASE("The tab of a panel shows its number until that is 0")
{
    int32 Left = 2;
    FUIPanelDesc Panel("Tests.Panel", "Localization");
    CHECK(Panel.GetTabTitle() == "Localization");
    Panel.GetCount = [&Left]()
    {
        return Left;
    };
    CHECK(Panel.GetTabTitle() == "Localization  2");
    Left = 0;
    CHECK(Panel.GetTabTitle() == "Localization");
}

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
            UI->BeginFrame();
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

TEST_CASE("The game shows in the whole window until a panel shows it, and nowhere while that panel is hidden")
{
    MUITest Test([] {});
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(1);
    FVector2 Position;
    FVector2 Size;
    CHECK(LUILibrary::GetGameArea(Position, Size));
    CHECK(Size == LUILibrary::GetCentralSize());
    LUILibrary::SetGameArea(FVector2(20.0f, 30.0f), FVector2(400.0f, 200.0f));
    Test.Draw(1);
    CHECK(LUILibrary::GetGameArea(Position, Size));
    CHECK(Position == FVector2(20.0f, 30.0f));
    CHECK(Size == FVector2(400.0f, 200.0f));
    Test.Draw(2);
    CHECK_FALSE(LUILibrary::GetGameArea(Position, Size));
}
