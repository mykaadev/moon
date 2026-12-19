#include "MainWindow/UI/SDocumentRow.h"

#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "ViewportPanel/Library/FViewport.h"

SDocumentRow::SDocumentRow(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SDocumentRow::Draw()
{
    const FDocumentRowView Row = FMainWindow::GetDocumentRow(Editor);
    if (SUI::BeginTopBar("Documents", RowHeight, EUISurface::Base))
    {
        DrawTabs(Row);
        DrawTabMenu(Row);
    }
    SUI::EndTopBar();
}

void SDocumentRow::DrawTabs(const FDocumentRowView& Row)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FString Tooltip;
    {
        const SUICanvas Canvas("DocumentRow", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(RowHeight)));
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
        const float Room = FMath::Max(Size.X - SUI::Scaled(PlusPixels), 0.0f);
        const float End = FMainWindow::ScrollTabs(Editor, Widths, Active, Room, Canvas.GetWheel());
        float Left = -FMainWindow::GetTabScroll(Editor);
        for (int32 Index = 0; Index < Row.Tabs.Num(); ++Index)
        {
            const float Right = Left + Widths[Index];
            if (Right > 0.0f && Left < End)
            {
                const bool bHovered = Canvas.IsHovered() && Mouse.X >= Left && Mouse.X < FMath::Min(Right, End);
                DrawTab(Canvas, Row, Index, Left, Widths[Index], bHovered);
                Tooltip = bHovered ? Row.Tabs[Index].Tooltip : Tooltip;
            }
            Left = Right;
        }
        FollowDrag(Canvas, Row);

        // Then + opens another scene, over the tabs that do not fit
        const bool bOverPlus = Canvas.IsHovered() && Mouse.X > End && Mouse.X < End + SUI::Scaled(PlusPixels);
        Canvas.FillRect(FVector2(End, 0.0f), FVector2(Size.X, Size.Y - 1.0f), Colors.Base);
        Canvas.Text(FVector2(End + SUI::Scaled(10.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f), "+",
            bOverPlus ? Colors.Text : Colors.TextMuted);
        if (bOverPlus)
        {
            Tooltip = "Open another scene";
        }
        if (Canvas.WasClicked() && bOverPlus && Row.bCanOpenOther)
        {
            FViewport::OpenOtherScene(Editor);
        }
    }
    SUI::Tooltip(Tooltip);
}

float SDocumentRow::GetTabWidth(const FDocumentRowTab& Tab)
{
    return SUI::MeasureText(Tab.Name) + SUI::Scaled(Tab.bCanClose ? 40.0f + ClosePixels : 40.0f);
}

void SDocumentRow::DrawTab(const SUICanvas& Canvas, const FDocumentRowView& Row, int32 Index, float Left, float Width, bool bHovered)
{
    // An icon, the name, the unsaved mark, and a close mark on a closable tab
    const FDocumentRowTab& Tab = Row.Tabs[Index];
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    const float CloseWidth = SUI::Scaled(ClosePixels);
    Canvas.FillRect(FVector2(Left, 0.0f), FVector2(Left + Width, Size.Y), Tab.bActive ? Colors.Panel : (bHovered ? Colors.Hover : Colors.Base));
    if (Tab.bActive)
    {
        Canvas.FillRect(FVector2(Left, 0.0f), FVector2(Left + Width, SUI::Scaled(2.0f)), Colors.Accent);
    }
    if (Tab.bUnsaved)
    {
        Canvas.FillCircle(FVector2(Left + SUI::Scaled(4.0f), Size.Y * 0.5f), SUI::Scaled(2.5f), Colors.Accent);
    }
    Canvas.Line(FVector2(Left + Width - 0.5f, SUI::Scaled(5.0f)), FVector2(Left + Width - 0.5f, Size.Y - SUI::Scaled(5.0f)), Colors.LineSoft);
    Canvas.Text(FVector2(Left + SUI::Scaled(10.0f), TextTop), SUI::IconText(Tab.Icon),
        Tab.bActive ? Tab.IconColor : FColor::Lerp(Colors.Base, Tab.IconColor, 0.6f));
    Canvas.Text(FVector2(Left + SUI::Scaled(28.0f), TextTop), Tab.Name, Tab.bActive ? Colors.Text : Colors.TextMuted);
    const bool bOverClose = Tab.bCanClose && bHovered && Mouse.X >= Left + Width - CloseWidth - SUI::Scaled(4.0f);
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
        FMainWindow::PressTab(Editor, Index);
    }
    if (Canvas.WasRightClicked())
    {
        MenuTab = Index;
        SUI::OpenPopupMenu("DocumentRow.Menu");
    }
    else if ((Canvas.WasClicked() && bOverClose) || Canvas.WasMiddleClicked())
    {
        FMainWindow::CloseTab(Editor, Tab);
    }
    else if (Canvas.WasClicked())
    {
        FMainWindow::ShowTab(Editor, Tab);
    }
}

void SDocumentRow::FollowDrag(const SUICanvas& Canvas, const FDocumentRowView& Row)
{
    const bool bHeld = Canvas.IsDragging(EUIMouseButton::Left) || Canvas.WasPressed();
    FMainWindow::DragTab(Editor, Row, bHeld, Canvas.GetMousePosition().Y > Canvas.GetSize().Y + SUI::Scaled(PullPixels));
}

void SDocumentRow::DrawTabMenu(const FDocumentRowView& Row)
{
    if (!SUI::BeginPopupMenu("DocumentRow.Menu"))
    {
        return;
    }
    if (Row.Tabs.IsValidIndex(MenuTab))
    {
        const FDocumentRowTab& Tab = Row.Tabs[MenuTab];
        if (SUI::MenuItem("Close", "", false, Tab.bCanClose))
        {
            FMainWindow::CloseTab(Editor, Tab);
        }
        if (SUI::MenuItem("Close Other Tabs", "", false, Row.Tabs.Num() > 1))
        {
            FMainWindow::CloseOtherTabs(Editor, Row, MenuTab);
        }
        SUI::Separator();
        if (SUI::MenuItem("Undock", "", false, Tab.Document == IndexNone))
        {
            FMainWindow::UndockTab(Editor, Tab);
        }
        if (Tab.Document != IndexNone)
        {
            SUI::Tooltip("The scene and its prefabs stay in the main window");
        }
    }
    SUI::EndPopupMenu();
}
