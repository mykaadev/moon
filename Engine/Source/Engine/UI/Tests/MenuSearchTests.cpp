#include "MUITest.h"

#include "UI/Widgets/SUIMenuSearch.h"

TEST_CASE("A menu with a search closes at the first Esc, also after some text")
{
    bool bOpen = false;
    bool bAsked = true;
    MUITest Test([&bOpen, &bAsked]()
    {
        if (bAsked)
        {
            SUI::OpenPopupMenu("Menu");
            bAsked = false;
        }
        bOpen = SUI::BeginPopupMenu("Menu");
        if (bOpen)
        {
            {
                SUIMenuSearch Search("Search", 200.0f);
                (void)Search.Shows("Rock");
                SUI::Text("Rock");
                (void)Search.WasPicked();
            }
            SUI::EndPopupMenu();
        }
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(3);
    CHECK(bOpen);
    Test.Press(ImGuiKey_Escape);
    CHECK_FALSE(bOpen);

    bAsked = true;
    Test.Draw(3);
    CHECK(bOpen);
    ImGui::GetIO().AddInputCharacter('R');
    Test.Draw(2);
    Test.Press(ImGuiKey_Escape);
    CHECK_FALSE(bOpen);
}
