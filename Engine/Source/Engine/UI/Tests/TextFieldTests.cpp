#include "MUITest.h"

#include <imgui_internal.h>

// A text field that has the keyboard and a long text, as Draw shows it
class MTextFieldTest final
{
public: // Functions
    /** Shows the field, and waits until it has the keyboard */
    explicit MTextFieldTest(TFunction<void(FString&)> InDraw) : Draw(MoveTemp(InDraw))
    {
        for (int32 Index = 0; Index < LongLength; ++Index)
        {
            Text.AppendChar(static_cast<char>('a' + Index % 26));
        }
        if (Test.IsValid())
        {
            Test.Draw(1);
            bFocus = true;
            Test.Draw(4);
        }
    }

    /** Types Added after the text */
    void Type(const FString& Added)
    {
        Test.Press(ImGuiKey_End);
        ImGui::GetIO().AddInputCharactersUTF8(Added.GetCStr());
        Test.Draw(3);
    }

public: // Variables
    /** Longer than any text that fields could hold before */
    static constexpr int32 LongLength = 3000;

    /** What the field shows and writes */
    FString Text;

    /** The UI with the field */
    MUITest Test = MUITest([this]()
    {
        if (bFocus)
        {
            LUILibrary::FocusNext();
            bFocus = false;
        }
        Draw(Text);
    });

private: // Variables
    /** Draws the field with its text */
    TFunction<void(FString&)> Draw;

    /** True when the next frame gives the field the keyboard */
    bool bFocus = false;
};

TEST_CASE("Text fields: a value keeps a long text when its field is left")
{
    EUIFieldEvent Last = EUIFieldEvent::None;
    MTextFieldTest Field([&Last](FString& Text)
    {
        const EUIFieldEvent Event = LUILibrary::ValueField("Value", Text);
        Last = Event != EUIFieldEvent::None ? Event : Last;
    });
    if (!Field.Test.IsValid())
    {
        return;
    }
    const FString Whole = Field.Text;
    Field.Test.Press(ImGuiKey_Enter);
    CHECK(Last == EUIFieldEvent::Submitted);
    CHECK(Field.Text == Whole);
}
