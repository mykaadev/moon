#include "MUITest.h"
#include "UI/Widgets/WUILongListWidget.h"

// A table of 100 rows with room for 10, which draws only the rows LUILibrary::IsRowVisible asks for
struct FTestTable final
{
public: // Functions
    /** Shows the table */
    FTestTable()
    {
        if (Test.IsValid())
        {
            Test.Draw(3);
        }
    }

    /** Scrolls the table down to its end */
    void ScrollToEnd()
    {
        bScrollToEnd = true;
        Test.Draw(3);
    }

private: // Functions
    /** Draws the table */
    void DrawTable()
    {
        const FUIColumn Columns[] = {FUIColumn::Stretched("Name")};
        Drawn.Clear();
        Focused = IndexNone;
        if (!LUILibrary::BeginTable("Rows", Columns, LUILibrary::GetTableHeight(10, false), false))
        {
            return;
        }
        if (bScrollToEnd)
        {
            ImGui::SetScrollY(ImGui::GetScrollMaxY());
            bScrollToEnd = false;
        }
        for (int32 Row = 0; Row < 100; ++Row)
        {
            LUILibrary::TableRow();
            if (!LUILibrary::IsRowVisible())
            {
                continue;
            }
            LUILibrary::TableColumn();
            if (bFocusFirst && Row == 0)
            {
                LUILibrary::FocusNext();
                bFocusFirst = false;
            }
            (void)LUILibrary::SelectableRow(FString::Format("Row.{}", Row), false);
            Focused = ImGui::IsItemFocused() ? Row : Focused;
            Drawn.Add(Row);
        }
        LUILibrary::EndTable();
    }

public: // Variables
    /** The UI that shows the table */
    MUITest Test = MUITest([this]() { DrawTable(); });

    /** The rows the last frame drew */
    TArray<int32> Drawn;

    /** The row that has the keyboard, or IndexNone */
    int32 Focused = IndexNone;

private: // Variables
    /** True when the next frame gives the first row the keyboard */
    bool bFocusFirst = false;

    /** True when the next frame scrolls to the end */
    bool bScrollToEnd = false;
};

TEST_CASE("Table rows: a table of 20000 rows makes only those in view, and scrolls to the one it has to show")
{
    static constexpr int32 Count = 20000;
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name")};
    bool bAll = false;
    int32 Shown = IndexNone;
    TArray<int32> Drawn;
    float Range = 0.0f;
    MUITest Test([&]()
    {
        Drawn.Clear();
        const int32 Rows = bAll ? 200 : Count;
        if (!LUILibrary::BeginTable("Rows", Columns, LUILibrary::GetTableHeight(10), true))
        {
            return;
        }
        int32 First = 0;
        int32 Needed = Rows;
        if (!bAll)
        {
            WUILongListWidget::FindTableRows(Rows, Shown, First, Needed);
            WUILongListWidget::LeaveTableRows(First);
        }
        for (int32 Row = First; Row < First + Needed; ++Row)
        {
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            (void)LUILibrary::SelectableRow(FString::Format("Row.{}", Row), false);
            Drawn.Add(Row);
        }
        if (!bAll)
        {
            WUILongListWidget::LeaveTableRows(Rows - First - Needed);
        }
        Range = ImGui::GetScrollMaxY() + ImGui::GetWindowHeight();
        LUILibrary::EndTable();
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(3);
    CHECK(Drawn.First() == 0);
    CHECK(Drawn.Num() < 15);
    const float LongRange = Range;
    Shown = 12345;
    Test.Draw(3);
    CHECK(Drawn.Contains(12345));
    CHECK(Drawn.Num() < 15);
    Shown = Count - 1;
    Test.Draw(3);
    CHECK(Drawn.Last() == Count - 1);
    Shown = 0;
    Test.Draw(3);
    CHECK(Drawn.First() == 0);

    // The rows that are left out take the room of those that are drawn
    bAll = true;
    Test.Draw(3);
    CHECK(Drawn.Num() == 200);
    const float Header = LUILibrary::GetTableHeight(1) - LUILibrary::GetTableHeight(1, false);
    const float Drawn200 = Range - Header;
    CHECK(LMathLibrary::Abs(LongRange - Header - Drawn200 * 100.0f) < Drawn200);
}
