#include "MUITest.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "UI/Widgets/WUILongListWidget.h"

// A region of 100 rows of three tiles with room for a few, which draws only the rows WUILongListWidget::SkipRow asks for
struct FTestTiles final
{
public: // Functions
    /** Shows the tiles; with bInAll every row is drawn */
    explicit FTestTiles(bool bInAll) : bAll(bInAll)
    {
        if (Test.IsValid())
        {
            Test.Draw(3);
        }
    }

    /** Scrolls the region down to its end */
    void ScrollToEnd()
    {
        bScrollToEnd = true;
        Test.Draw(3);
    }

private: // Functions
    /** Draws the tiles */
    void DrawTiles()
    {
        Drawn.Clear();
        Held = IndexNone;
        LUILibrary::BeginRegion("Tiles", FVector2(300.0f, 200.0f));
        if (bScrollToEnd)
        {
            ImGui::SetScrollY(ImGui::GetScrollMaxY());
            bScrollToEnd = false;
        }
        const float Height = 40.0f;
        for (int32 Row = 0; Row < 100; ++Row)
        {
            if (!bAll && WUILongListWidget::SkipRow(Height))
            {
                continue;
            }
            Drawn.Add(Row);
            for (int32 Column = 0; Column < 3; ++Column)
            {
                if (Column > 0)
                {
                    LUILibrary::SameLine();
                }
                DrawTile(Row, Column, Height);
            }
        }
        ScrollRange = ImGui::GetScrollMaxY();
        LUILibrary::EndRegion();
    }

    /** Draws one tile */
    void DrawTile(int32 Row, int32 Column, float Height)
    {
        LUILibrary::BeginGroup();
        {
            const WUICanvasWidget Canvas(FString::Format("Tile.{}.{}", Row, Column), FVector2(60.0f, Height));
            Held = Canvas.IsDragging(EUIMouseButton::Left) ? Row : Held;
            if (Row == 0 && Column == 0)
            {
                FirstTile = ImGui::GetItemRectMin();
            }
        }
        LUILibrary::EndGroup();
    }

public: // Variables
    /** The UI that shows the tiles */
    MUITest Test = MUITest([this]() { DrawTiles(); });

    /** The rows the last frame drew */
    TArray<int32> Drawn;

    /** The row whose tile the mouse holds, or IndexNone */
    int32 Held = IndexNone;

    /** How far the region scrolls */
    float ScrollRange = 0.0f;

    /** Where the first tile is */
    ImVec2 FirstTile;

private: // Variables
    /** True when every row is drawn */
    bool bAll = false;

    /** True when the next frame scrolls to the end */
    bool bScrollToEnd = false;
};

TEST_CASE("Long lists: only the rows in view are drawn, and the list scrolls as far as with every row")
{
    FTestTiles Tiles(false);
    if (!Tiles.Test.IsValid())
    {
        return;
    }
    CHECK(Tiles.Drawn.Contains(0));
    CHECK(Tiles.Drawn.Num() < 10);
    const float Range = Tiles.ScrollRange;
    Tiles.ScrollToEnd();
    CHECK(Tiles.Drawn.Contains(99));
    CHECK_FALSE(Tiles.Drawn.Contains(50));
    CHECK(Tiles.Drawn.Num() < 10);
    CHECK(Tiles.ScrollRange == Range);
}

TEST_CASE("Long lists: the empty rows are exactly as tall as the drawn ones")
{
    float Range = 0.0f;
    {
        const FTestTiles Every(true);
        CHECK((!Every.Test.IsValid() || Every.Drawn.Num() == 100));
        Range = Every.ScrollRange;
    }
    const FTestTiles Tiles(false);
    CHECK(Tiles.ScrollRange == Range);
}

TEST_CASE("Long lists: the empty menu items are exactly as tall as the drawn ones")
{
    int32 Drawn = 0;
    const auto Measure = [&Drawn](bool bAll)
    {
        float Range = 0.0f;
        MUITest Test([bAll, &Range, &Drawn]()
        {
            Drawn = 0;
            LUILibrary::BeginRegion("Items", FVector2(300.0f, 200.0f));
            for (int32 Row = 0; Row < 100; ++Row)
            {
                if (bAll || !WUILongListWidget::SkipMenuItem())
                {
                    (void)LUILibrary::MenuItem(FString::Format("Item {}", Row));
                    ++Drawn;
                }
            }
            Range = ImGui::GetScrollMaxY();
            LUILibrary::EndRegion();
        });
        if (Test.IsValid())
        {
            Test.Draw(3);
        }
        return Range;
    };
    const float Range = Measure(true);
    CHECK(Measure(false) == Range);
    CHECK(Drawn < 20);
}

TEST_CASE("Long lists: a log that draws only the lines in view looks the same as one that draws all")
{
    // The place of each line drawn, by its number, and how far the log scrolls both ways
    struct FTestLog final
    {
        TArray<int32> Lines;
        TArray<float> Places;
        FVector2 Range;
    };
    const auto Draw = [](bool bAll, float Scroll)
    {
        FTestLog Log;
        float Width = 0.0f;
        float NextScroll = 0.0f;
        MUITest Test([&]()
        {
            Log = FTestLog();
            LUILibrary::BeginLog("Lines", FVector2(300.0f, 200.0f), EUILog::Rows);
            ImGui::SetScrollY(NextScroll);
            const float Height = LUILibrary::GetLogLineHeight();
            int32 First = 0;
            int32 Count = 1000;
            if (!bAll)
            {
                WUILongListWidget::FindRows(Height, First, Count);
            }
            const int32 End = LMathLibrary::Min(First + Count, 1000);
            WUILongListWidget::LeaveRows(First, Height);
            for (int32 Line = First; Line < End; ++Line)
            {
                Log.Lines.Add(Line);
                Log.Places.Add(ImGui::GetCursorScreenPos().y);
                LUILibrary::LogEntry("0.000", "Test", Line == 3 ? FStringView("The widest line of this log, wider than the log is") : FStringView("Short"));
            }
            WUILongListWidget::LeaveRows(1000 - End, Height);
            WUILongListWidget::KeepWidth(Width);
            Log.Range = FVector2(ImGui::GetScrollMaxX(), ImGui::GetScrollMaxY());
            LUILibrary::EndLog(false);
        });
        if (Test.IsValid())
        {
            Test.Draw(3);
            NextScroll = Scroll;
            Test.Draw(3);
        }
        return Log;
    };
    for (const float Scroll : {0.0f, 95.0f, 7000.0f, 1000000.0f})
    {
        const FTestLog All = Draw(true, Scroll);
        const FTestLog Some = Draw(false, Scroll);
        CHECK(Some.Range == All.Range);
        CHECK(Some.Lines.Num() < 15);
        for (int32 Index = 0; Index < Some.Lines.Num(); ++Index)
        {
            CHECK(Some.Places[Index] == All.Places[Some.Lines[Index]]);
        }
        if (!All.Lines.IsEmpty())
        {
            CHECK(All.Range.X > 0.0f);
            CHECK_FALSE(Some.Lines.IsEmpty());
        }
    }
}

TEST_CASE("Long lists: a tile that the mouse holds is drawn and held while its row is scrolled away")
{
    FTestTiles Tiles(false);
    if (!Tiles.Test.IsValid())
    {
        return;
    }
    ImGuiIO& Io = ImGui::GetIO();
    Io.AddMousePosEvent(Tiles.FirstTile.x + 5.0f, Tiles.FirstTile.y + 5.0f);
    Tiles.Test.Draw(2);
    Io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    Tiles.Test.Draw(2);
    REQUIRE(Tiles.Held == 0);
    Tiles.ScrollToEnd();
    CHECK(Tiles.Held == 0);
    CHECK(Tiles.Drawn.Contains(99));
    CHECK_FALSE(Tiles.Drawn.Contains(50));
    Io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    Tiles.Test.Draw(2);
    CHECK(Tiles.Held == IndexNone);
}
