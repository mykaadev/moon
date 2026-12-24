#include "MUITest.h"
#include "UI/Widgets/SUILongList.h"

// A table of 100 rows with room for 10, which draws only the rows SUI::IsRowVisible asks for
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

    /** Gives the first row the keyboard */
    void FocusFirstRow()
    {
        bFocusFirst = true;
        Test.Draw(4);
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
        if (!SUI::BeginTable("Rows", Columns, SUI::GetTableHeight(10, false), false))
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
            SUI::TableRow();
            if (!SUI::IsRowVisible())
            {
                continue;
            }
            SUI::TableColumn();
            if (bFocusFirst && Row == 0)
            {
                SUI::FocusNext();
                bFocusFirst = false;
            }
            (void)SUI::SelectableRow(FString::Format("Row.{}", Row), false);
            Focused = ImGui::IsItemFocused() ? Row : Focused;
            Drawn.Add(Row);
        }
        SUI::EndTable();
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

TEST_CASE("Table rows: a panel knows that a popup of its own is open, and not that of another panel")
{
    bool bOpen = false;
    bool bOpenNow = false;
    bool bOther = false;
    MUITest Test([&]()
    {
        SUI::BeginRegion("Other", FVector2(100.0f, 50.0f));
        bOther = SUI::IsPopupOpen();
        SUI::EndRegion();
        SUI::BeginRegion("Own", FVector2(100.0f, 50.0f));
        bOpen = SUI::IsPopupOpen();
        if (bOpenNow)
        {
            SUI::OpenPopupMenu("Menu");
            bOpenNow = false;
        }
        if (SUI::BeginPopupMenu("Menu"))
        {
            (void)SUI::MenuItem("Item");
            SUI::EndPopupMenu();
        }
        SUI::EndRegion();
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(2);
    CHECK_FALSE(bOpen);
    bOpenNow = true;
    Test.Draw(3);
    CHECK(bOpen);
    CHECK_FALSE(bOther);
}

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
        if (!SUI::BeginTable("Rows", Columns, SUI::GetTableHeight(10), true))
        {
            return;
        }
        int32 First = 0;
        int32 Needed = Rows;
        if (!bAll)
        {
            SUILongList::FindTableRows(Rows, Shown, First, Needed);
            SUILongList::LeaveTableRows(First);
        }
        for (int32 Row = First; Row < First + Needed; ++Row)
        {
            SUI::TableRow();
            SUI::TableColumn();
            (void)SUI::SelectableRow(FString::Format("Row.{}", Row), false);
            Drawn.Add(Row);
        }
        if (!bAll)
        {
            SUILongList::LeaveTableRows(Rows - First - Needed);
        }
        Range = ImGui::GetScrollMaxY() + ImGui::GetWindowHeight();
        SUI::EndTable();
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
    const float Header = SUI::GetTableHeight(1) - SUI::GetTableHeight(1, false);
    const float Drawn200 = Range - Header;
    CHECK(FMath::Abs(LongRange - Header - Drawn200 * 100.0f) < Drawn200);
}

TEST_CASE("Table rows: only the rows in view are drawn, at any place of the list")
{
    FTestTable Table;
    if (!Table.Test.IsValid())
    {
        return;
    }
    CHECK(Table.Drawn.Contains(0));
    CHECK(Table.Drawn.Contains(9));
    CHECK(Table.Drawn.Num() < 15);
    Table.ScrollToEnd();
    CHECK(Table.Drawn.Contains(90));
    CHECK(Table.Drawn.Contains(99));
    CHECK_FALSE(Table.Drawn.Contains(50));
    CHECK(Table.Drawn.Num() < 15);
}

TEST_CASE("Table rows: the keyboard moves past the rows in view, and back from a row out of view")
{
    FTestTable Table;
    if (!Table.Test.IsValid())
    {
        return;
    }
    Table.FocusFirstRow();
    REQUIRE(Table.Focused == 0);
    for (int32 Row = 1; Row <= 20; ++Row)
    {
        Table.Test.Press(ImGuiKey_DownArrow);
        REQUIRE(Table.Focused == Row);
    }

    // The row with the keyboard is scrolled away, and still has it
    Table.ScrollToEnd();
    CHECK(Table.Focused == 20);
    Table.Test.Press(ImGuiKey_UpArrow);
    CHECK(Table.Focused == 19);
    CHECK_FALSE(Table.Drawn.Contains(99));

    Table.Test.Press(ImGuiKey_PageDown);
    CHECK(Table.Focused > 24);
    Table.Test.Press(ImGuiKey_End);
    CHECK(Table.Focused == 99);
    Table.Test.Press(ImGuiKey_Home);
    CHECK(Table.Focused == 0);
}

TEST_CASE("Text beside a badge sits as high as the other text of its line, in a table and out of it")
{
    TArray<float> InRow;
    TArray<float> InLine;
    MUITest Test([&InRow, &InLine]()
    {
        InRow.Clear();
        InLine.Clear();
        const FUIColumn Columns[] = {FUIColumn::Stretched("Name"), FUIColumn::Stretched("State")};
        if (SUI::BeginTable("Rows", Columns, SUI::GetTableHeight(2, false), false))
        {
            SUI::TableRow();
            SUI::TableColumn();
            (void)SUI::SelectableRow("Row", false);
            SUI::Text("Name");
            InRow.Add(ImGui::GetItemRectMin().y);
            SUI::TableColumn();
            SUI::Badge("Read", EUITone::Muted);
            SUI::SameLine();
            SUI::Text("State");
            InRow.Add(ImGui::GetItemRectMin().y);
            SUI::EndTable();
        }
        SUI::Text("Before");
        InLine.Add(ImGui::GetItemRectMin().y);
        SUI::SameLine();
        SUI::Badge("Read", EUITone::Muted);
        SUI::SameLine();
        SUI::Text("After");
        InLine.Add(ImGui::GetItemRectMin().y);
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(3);
    REQUIRE(InRow.Num() == 2);
    CHECK(InRow[0] == doctest::Approx(InRow[1]));
    REQUIRE(InLine.Num() == 2);
    CHECK(InLine[0] == doctest::Approx(InLine[1]));
}
