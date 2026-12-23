#include "MUITest.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUILongList.h"

// A region of 100 rows of three tiles with room for a few, which draws only the rows SUILongList::SkipRow asks for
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
        SUI::BeginRegion("Tiles", FVector2(300.0f, 200.0f));
        if (bScrollToEnd)
        {
            ImGui::SetScrollY(ImGui::GetScrollMaxY());
            bScrollToEnd = false;
        }
        const float Height = 40.0f;
        for (int32 Row = 0; Row < 100; ++Row)
        {
            if (!bAll && SUILongList::SkipRow(Height))
            {
                continue;
            }
            Drawn.Add(Row);
            for (int32 Column = 0; Column < 3; ++Column)
            {
                if (Column > 0)
                {
                    SUI::SameLine();
                }
                DrawTile(Row, Column, Height);
            }
        }
        ScrollRange = ImGui::GetScrollMaxY();
        SUI::EndRegion();
    }

    /** Draws one tile */
    void DrawTile(int32 Row, int32 Column, float Height)
    {
        SUI::BeginGroup();
        {
            const SUICanvas Canvas(FString::Format("Tile.{}.{}", Row, Column), FVector2(60.0f, Height));
            Held = Canvas.IsDragging(EUIMouseButton::Left) ? Row : Held;
            if (Row == 0 && Column == 0)
            {
                FirstTile = ImGui::GetItemRectMin();
            }
        }
        SUI::EndGroup();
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
            SUI::BeginRegion("Items", FVector2(300.0f, 200.0f));
            for (int32 Row = 0; Row < 100; ++Row)
            {
                if (bAll || !SUILongList::SkipMenuItem())
                {
                    (void)SUI::MenuItem(FString::Format("Item {}", Row));
                    ++Drawn;
                }
            }
            Range = ImGui::GetScrollMaxY();
            SUI::EndRegion();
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
