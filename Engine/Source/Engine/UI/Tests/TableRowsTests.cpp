#include "CoreMinimal.h"
#include "Platform/MWindow.h"
#include "Settings/MSettings.h"
#include "UI/MUIContext.h"
#include "UI/MUIPanelRegistry.h"
#include "UI/Widgets/SUI.h"

#include <doctest/doctest.h>
#include <imgui.h>

// A table of 100 rows with room for 10, which draws only the rows SUI::IsRowVisible asks for
struct FTestTable final
{
public: // Functions
    /** Makes the UI in a window without a screen, and shows the table */
    FTestTable()
    {
        FWindowDesc Desc;
        Desc.Title = "Table test";
        Desc.bOffscreen = true;
        TResult<TUniquePtr<MWindow>> Created = MWindow::Create(Desc);
        if (Created.IsError())
        {
            MESSAGE("Offscreen window unavailable: ", Created.GetError().Message.GetCStr());
            return;
        }
        Window = Created.StealValue();
        TResult<TUniquePtr<MUIContext>> Made = MUIContext::Create(Settings, Panels, *Window);
        REQUIRE(Made.IsOk());
        UI = Made.StealValue();

        // A renderer says this once it draws; here the letters are only measured
        ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        Draw(3);
    }

    /** Draws Frames frames, and keeps what the last one drew */
    void Draw(int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            UI->BeginFrame();
            SUI::BeginFullWindow("Test");
            DrawTable();
            SUI::EndFullWindow();
            (void)UI->EndFrame();
        }
    }

    /** Presses Key, lets go, and draws until the table has followed */
    void Press(ImGuiKey Key)
    {
        ImGui::GetIO().AddKeyEvent(Key, true);
        Draw(1);
        ImGui::GetIO().AddKeyEvent(Key, false);
        Draw(3);
    }

    /** Gives the first row the keyboard */
    void FocusFirstRow()
    {
        bFocusFirst = true;
        Draw(4);
    }

    /** Scrolls the table down to its end */
    void ScrollToEnd()
    {
        bScrollToEnd = true;
        Draw(3);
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
    /** The settings the UI reads */
    MSettings Settings;

    /** The panels of the UI: none */
    MUIPanelRegistry Panels;

    /** The window the UI belongs to */
    TUniquePtr<MWindow> Window;

    /** The UI; null without an offscreen window */
    TUniquePtr<MUIContext> UI;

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

TEST_CASE("Table rows: only the rows in view are drawn, at any place of the list")
{
    FTestTable Table;
    if (!Table.UI.IsValid())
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
    if (!Table.UI.IsValid())
    {
        return;
    }
    Table.FocusFirstRow();
    REQUIRE(Table.Focused == 0);
    for (int32 Row = 1; Row <= 20; ++Row)
    {
        Table.Press(ImGuiKey_DownArrow);
        REQUIRE(Table.Focused == Row);
    }

    // The row with the keyboard is scrolled away, and still has it
    Table.ScrollToEnd();
    CHECK(Table.Focused == 20);
    Table.Press(ImGuiKey_UpArrow);
    CHECK(Table.Focused == 19);
    CHECK_FALSE(Table.Drawn.Contains(99));

    Table.Press(ImGuiKey_PageDown);
    CHECK(Table.Focused > 24);
    Table.Press(ImGuiKey_End);
    CHECK(Table.Focused == 99);
    Table.Press(ImGuiKey_Home);
    CHECK(Table.Focused == 0);
}
