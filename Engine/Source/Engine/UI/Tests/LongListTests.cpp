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
