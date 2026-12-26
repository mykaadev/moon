#include "Editor/MainWindow/Widgets/WDocumentRowWidget.h"

#include "Editor/MainWindow/Tools/MMainWindowTool.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

WDocumentRowWidget::WDocumentRowWidget(MEditor& InEditor)
    : Editor(InEditor)
{
}

void WDocumentRowWidget::Draw()
{
    const FDocumentRowView Row = Editor.GetTool<MMainWindowTool>().GetDocumentRow();
    if (LUILibrary::BeginTopBar("Documents", RowHeight, EUISurface::Base))
    {
        DrawTabs(Row);
        DrawTabMenu(Row);
    }
    LUILibrary::EndTopBar();
}

void WDocumentRowWidget::DrawTabs(const FDocumentRowView& Row)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    FString Tooltip;
    {
        const WUICanvasWidget Canvas("DocumentRow", FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(RowHeight)));
        const FVector2 Size = Canvas.GetSize();
        const FVector2 Mouse = Canvas.GetMousePosition();
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Base);
        Canvas.Line(FVector2(0.0f, Size.Y - 0.5f), FVector2(Size.X, Size.Y - 0.5f), Colors.LineSoft);

        // The tabs keep room for + after them, and scroll with the wheel when they need more
        TArray<float> Widths;
        int32 Active = IndexNone;
        for (const FDocumentRowTab& Tab : Row.Tabs)
        {
            Active = Tab.bActive ? Widths.Num() : Active;
            Widths.Add(GetTabWidth(Tab));
        }
        const float Room = LMathLibrary::Max(Size.X - LUILibrary::Scaled(PlusPixels), 0.0f);
        const float End = Editor.GetTool<MMainWindowTool>().ScrollTabs(Widths, Active, Room, Canvas.GetWheel());
        float Left = -Editor.GetTool<MMainWindowTool>().GetTabScroll();
        for (int32 Index = 0; Index < Row.Tabs.Num(); ++Index)
        {
            const float Right = Left + Widths[Index];
            if (Right > 0.0f && Left < End)
            {
                const bool bHovered = Canvas.IsHovered() && Mouse.X >= Left && Mouse.X < LMathLibrary::Min(Right, End);
                DrawTab(Canvas, Row, Index, Left, Widths[Index], bHovered);
                Tooltip = bHovered ? Row.Tabs[Index].Tooltip : Tooltip;
            }
            Left = Right;
        }
        FollowDrag(Canvas, Row);

        // Then + opens another scene, over the tabs that do not fit
        const bool bOverPlus = Canvas.IsHovered() && Mouse.X > End && Mouse.X < End + LUILibrary::Scaled(PlusPixels);
        Canvas.FillRect(FVector2(End, 0.0f), FVector2(Size.X, Size.Y - 1.0f), Colors.Base);
        Canvas.Text(FVector2(End + LUILibrary::Scaled(10.0f), (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f), "+",
            bOverPlus ? Colors.Text : Colors.TextMuted);
        if (bOverPlus)
        {
            Tooltip = "Open another scene";
        }
        if (Canvas.WasClicked() && bOverPlus && Row.bCanOpenOther)
        {
            LViewportLibrary::OpenOtherScene(Editor);
        }
    }
    LUILibrary::Tooltip(Tooltip);
}

float WDocumentRowWidget::GetTabWidth(const FDocumentRowTab& Tab)
{
    return LUILibrary::MeasureText(Tab.Name) + LUILibrary::Scaled(Tab.bCanClose ? 40.0f + ClosePixels : 40.0f);
}

void WDocumentRowWidget::DrawTab(const WUICanvasWidget& Canvas, const FDocumentRowView& Row, int32 Index, float Left, float Width, bool bHovered)
{
    // An icon, the name, the unsaved mark, and a close mark on a closable tab
    const FDocumentRowTab& Tab = Row.Tabs[Index];
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float TextTop = (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f;
    const float CloseWidth = LUILibrary::Scaled(ClosePixels);
    Canvas.FillRect(FVector2(Left, 0.0f), FVector2(Left + Width, Size.Y), Tab.bActive ? Colors.Panel : (bHovered ? Colors.Hover : Colors.Base));
    if (Tab.bActive)
    {
        Canvas.FillRect(FVector2(Left, 0.0f), FVector2(Left + Width, LUILibrary::Scaled(2.0f)), Colors.Accent);
    }
    if (Tab.bUnsaved)
    {
        Canvas.FillCircle(FVector2(Left + LUILibrary::Scaled(4.0f), Size.Y * 0.5f), LUILibrary::Scaled(2.5f), Colors.Accent);
    }
    Canvas.Line(FVector2(Left + Width - 0.5f, LUILibrary::Scaled(5.0f)), FVector2(Left + Width - 0.5f, Size.Y - LUILibrary::Scaled(5.0f)), Colors.LineSoft);
    Canvas.Text(FVector2(Left + LUILibrary::Scaled(10.0f), TextTop), LUILibrary::IconText(Tab.Icon),
        Tab.bActive ? Tab.IconColor : FColor::Lerp(Colors.Base, Tab.IconColor, 0.6f));
    Canvas.Text(FVector2(Left + LUILibrary::Scaled(28.0f), TextTop), Tab.Name, Tab.bActive ? Colors.Text : Colors.TextMuted);
    const bool bOverClose = Tab.bCanClose && bHovered && Mouse.X >= Left + Width - CloseWidth - LUILibrary::Scaled(4.0f);
    if (Tab.bCanClose)
    {
        Canvas.Text(FVector2(Left + Width - CloseWidth, TextTop), "\xC3\x97", bOverClose ? Colors.Text : Colors.TextFaint);
    }
    if (!bHovered)
    {
        return;
    }
    if (Canvas.WasPressed())
    {
        Editor.GetTool<MMainWindowTool>().PressTab(Index);
    }
    if (Canvas.WasRightClicked())
    {
        MenuTab = Index;
        LUILibrary::OpenPopupMenu("DocumentRow.Menu");
    }
    else if ((Canvas.WasClicked() && bOverClose) || Canvas.WasMiddleClicked())
    {
        Editor.GetTool<MMainWindowTool>().CloseTab(Tab);
    }
    else if (Canvas.WasClicked())
    {
        Editor.GetTool<MMainWindowTool>().ShowTab(Tab);
    }
}

void WDocumentRowWidget::FollowDrag(const WUICanvasWidget& Canvas, const FDocumentRowView& Row)
{
    const bool bHeld = Canvas.IsDragging(EUIMouseButton::Left) || Canvas.WasPressed();
    Editor.GetTool<MMainWindowTool>().DragTab(Row, bHeld, Canvas.GetMousePosition().Y > Canvas.GetSize().Y + LUILibrary::Scaled(PullPixels));
}

void WDocumentRowWidget::DrawTabMenu(const FDocumentRowView& Row)
{
    if (!LUILibrary::BeginPopupMenu("DocumentRow.Menu"))
    {
        return;
    }
    if (Row.Tabs.IsValidIndex(MenuTab))
    {
        const FDocumentRowTab& Tab = Row.Tabs[MenuTab];
        if (LUILibrary::MenuItem("Close", "", false, Tab.bCanClose))
        {
            Editor.GetTool<MMainWindowTool>().CloseTab(Tab);
        }
        if (LUILibrary::MenuItem("Close Other Tabs", "", false, Row.Tabs.Num() > 1))
        {
            Editor.GetTool<MMainWindowTool>().CloseOtherTabs(Row, MenuTab);
        }
        LUILibrary::Separator();
        if (LUILibrary::MenuItem("Undock", "", false, Tab.Document == IndexNone))
        {
            Editor.GetTool<MMainWindowTool>().UndockTab(Tab);
        }
        if (Tab.Document != IndexNone)
        {
            LUILibrary::Tooltip("The scene and its prefabs stay in the main window");
        }
    }
    LUILibrary::EndPopupMenu();
}
