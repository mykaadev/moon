#include "MUITest.h"

TEST_CASE("Shortcuts: the keys count when they match exactly, however the text is spaced")
{
    // As people type them into the settings
    static constexpr FStringView Shortcuts[] = {
        "Ctrl S", "  Ctrl   S ", "S Ctrl", "Ctrl A S", "Ctrl Nothing S", // Pressed
        "S", "Ctrl Shift S", "Ctrl Alt S", "Ctrl A", "Ctrl S Nothing", "Ctrl", "ctrl S", " ", "", // Not pressed
    };
    static constexpr int32 PressedCount = 5;
    int32 Presses[GetArrayCount(Shortcuts)] = {};
    MUITest Test([&Presses]()
    {
        for (int32 Index = 0; Index < GetArrayCount(Shortcuts); ++Index)
        {
            Presses[Index] += LUILibrary::IsShortcutPressed(Shortcuts[Index]) ? 1 : 0;
        }
    });
    if (!Test.IsValid())
    {
        return;
    }
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    Test.Draw(2);
    Test.Press(ImGuiKey_S);
    for (int32 Index = 0; Index < GetArrayCount(Shortcuts); ++Index)
    {
        CAPTURE(Index);
        CHECK(Presses[Index] == (Index < PressedCount ? 1 : 0));
    }
}
