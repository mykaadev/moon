#include "MUITest.h"

#include <imgui_internal.h>

// A field of several lines, 200 pixels wide, that takes the keyboard when a test asks for it
class MTextAreaTest final
{
public: // Functions
    /** Shows the field with InText */
    explicit MTextAreaTest(const FString& InText) : Text(InText)
    {
        if (Test.IsValid())
        {
            Test.Draw(3);
        }
    }

    /** Gives the field the keyboard */
    void Focus()
    {
        Next.bFocus = true;
        Test.Draw(4);
    }

    /** Puts Words in at the cursor */
    void Insert(FStringView Words)
    {
        Next.Insert = Words;
        Test.Draw(4);
    }

    /** Types Words */
    void Type(const FString& Words)
    {
        ImGui::GetIO().AddInputCharactersUTF8(Words.GetCStr());
        Test.Draw(3);
    }

public: // Variables
    /** What the field shows and writes */
    FString Text;

    /** What the next frame gives the field */
    FUITextArea Next;

    /** The height of the field in the last frame */
    float Height = 0.0f;

    /** How many frames changed the text */
    int32 Changes = 0;

    /** The UI with the field */
    MUITest Test = MUITest([this]()
    {
        LUILibrary::SetNextWidth(200.0f);
        Changes += LUILibrary::TextArea("Area", Text, Next) ? 1 : 0;
        Height = ImGui::GetItemRectSize().y;
        Next.bFocus = false;
        Next.Insert = {};
    });
};

TEST_CASE("Text areas: a text wraps, takes new lines and makes its field grow up to its most lines")
{
    MTextAreaTest Area("One");
    if (!Area.Test.IsValid())
    {
        return;
    }
    const float Low = Area.Height;
    Area.Focus();
    Area.Test.Press(ImGuiKey_Enter);
    Area.Type("two");
    CHECK(Area.Text == "One\ntwo");
    CHECK(Area.Height == Low);
    Area.Test.Press(ImGuiKey_Enter);
    Area.Type("three");
    CHECK(Area.Text == "One\ntwo\nthree");
    CHECK(Area.Height > Low);

    // Without a line break, the words that do not fit go below
    Area.Text = "A long text that does not fit into one line, nor into two lines of a field as narrow as this one is";
    Area.Test.Draw(2);
    const float High = Area.Height;
    CHECK(High > Low);
    Area.Text = FString(std::string(4000, 'x'));
    Area.Test.Draw(2);
    CHECK(Area.Height > High);
    CHECK(Area.Height < Low * 5.0f);
}

TEST_CASE("Text areas: what is put in goes to the cursor, also after a click elsewhere")
{
    MTextAreaTest Area("You found coins");
    if (!Area.Test.IsValid())
    {
        return;
    }

    // Nobody was in the field yet, so it goes to the end
    Area.Insert("!");
    CHECK(Area.Text == "You found coins!");
    Area.Type("?");
    CHECK(Area.Text == "You found coins!?");
    Area.Test.Press(ImGuiKey_Home);
    for (int32 Step = 0; Step < 10; ++Step)
    {
        Area.Test.Press(ImGuiKey_RightArrow);
    }
    ImGui::ClearActiveID();
    Area.Test.Draw(2);
    Area.Insert("{Count} ");
    CHECK(Area.Text == "You found {Count} coins!?");

    // The keyboard is back behind what went in
    Area.Type("old ");
    CHECK(Area.Text == "You found {Count} old coins!?");
}

TEST_CASE("Text areas: a text that its owner changes shows while the field has the keyboard")
{
    MTextAreaTest Area("Play");
    if (!Area.Test.IsValid())
    {
        return;
    }
    Area.Focus();
    Area.Type("er");
    CHECK(Area.Text == "Player");
    Area.Text = "Pl";
    Area.Test.Draw(2);
    CHECK(Area.Text == "Pl");
    Area.Type("us");
    CHECK(Area.Text == "Plus");
    CHECK(Area.Changes == 2);
}
