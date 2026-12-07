#include "MainWindow/UI/SEditorStatusBar.h"
#include "UI/Library/FUIStyles.h"

#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The bar's height, in pixels before scaling
static constexpr float BarHeight = 22.0f;

SEditorStatusBar::SEditorStatusBar(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SEditorStatusBar::Draw()
{
    if (!SUI::BeginBottomBar("StatusBar", BarHeight, EUISurface::Chrome))
    {
        SUI::EndBottomBar();
        return;
    }
    const FStatusBarView Status = FMainWindow::GetStatusBar(Editor);

    // What the editor does now, in a chip of its tone
    {
        const FUIChipColors Chip = FUIStyles::GetChipColors(SUI::GetStyle(), Status.StateTone);
        const SUIFontScope Font(EUIFont::Small);
        const float Width = SUI::MeasureText(Status.State, EUIFont::Small) + SUI::Scaled(14.0f);
        const SUICanvas Canvas("StatusBar.State", {Width, SUI::Scaled(BarHeight - 6.0f)});
        const FVector2 Size = Canvas.GetSize();
        Canvas.FillRect({0.0f, 0.0f}, Size, Chip.Background, SUI::Scaled(3.0f));
        Canvas.Text({SUI::Scaled(7.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f}, Status.State, Chip.Text);
    }

    // The scene and its entities, then the editor's build and the branch at the end
    SUI::SameLine(10.0f);
    SUI::TextInFont(Status.Scene, EUIFont::Small, EUITone::Muted);
    const float EndWidth = SUI::MeasureText(Status.BuildText, EUIFont::Small)
        + (Status.Branch.IsEmpty() ? 0.0f : SUI::MeasureText(Status.Branch, EUIFont::MonoSmall) + SUI::Scaled(30.0f))
        + SUI::Scaled(8.0f);
    SUI::SameLine();
    SUI::AlignRight(EndWidth);
    SUI::TextInFont(Status.BuildText, EUIFont::Small, EUITone::Faint);
    SUI::Tooltip("The configuration and the compiler that built this editor");
    if (!Status.Branch.IsEmpty())
    {
        SUI::SameLine(16.0f);
        SUI::TextInFont(Status.Branch, EUIFont::MonoSmall, EUITone::Muted);
        SUI::Tooltip("The branch of the project's repository");
    }
    SUI::EndBottomBar();
}
