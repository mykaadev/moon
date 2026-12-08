#include "MainWindow/UI/SEditorStatusBar.h"
#include "UI/Library/FUIStyles.h"

#include "Commands/MCommandArguments.h"
#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "Tasks/Library/FEditorTasks.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// The bar's height, in pixels before scaling
static constexpr float BarHeight = 22.0f;

// The width of a task's progress bar in the strip, in pixels before scaling
static constexpr float StripBarWidth = 120.0f;

// The width of the task list, in pixels before scaling
static constexpr float ListWidth = 320.0f;

// The id of the task list's popup
static constexpr FStringView ListId = "StatusBar.Tasks";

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

    // The scene and its entities, then the background tasks, the editor's build and the branch at the end
    SUI::SameLine(10.0f);
    SUI::TextInFont(Status.Scene, EUIFont::Small, EUITone::Muted);
    const float TasksWidth = MeasureTasks();
    const float EndWidth = (TasksWidth > 0.0f ? TasksWidth + SUI::Scaled(16.0f) : 0.0f)
        + SUI::MeasureText(Status.BuildText, EUIFont::Small)
        + (Status.Branch.IsEmpty() ? 0.0f : SUI::MeasureText(Status.Branch, EUIFont::MonoSmall) + SUI::Scaled(30.0f))
        + SUI::Scaled(8.0f);
    SUI::SameLine();
    SUI::AlignRight(EndWidth);
    if (TasksWidth > 0.0f)
    {
        DrawTasks();
        SUI::SameLine(16.0f);
    }
    SUI::TextInFont(Status.BuildText, EUIFont::Small, EUITone::Faint);
    SUI::Tooltip("The configuration and the compiler that built this editor");
    if (!Status.Branch.IsEmpty())
    {
        SUI::SameLine(16.0f);
        SUI::TextInFont(Status.Branch, EUIFont::MonoSmall, EUITone::Muted);
        SUI::Tooltip("The branch of the project's repository");
    }
    DrawTaskList();
    SUI::EndBottomBar();
}

float SEditorStatusBar::MeasureTasks() const
{
    const TArray<FEditorTask>& Tasks = FEditorTasks::GetTasks(Editor.GetTaskData());
    if (Tasks.IsEmpty())
    {
        return 0.0f;
    }
    const FEditorTask& Task = Tasks.Last();
    const FString More = Tasks.Num() > 1 ? FString::Format("+{}", Tasks.Num() - 1) : FString();
    return SUI::Scaled(8.0f + 7.0f + 6.0f) + SUI::MeasureText(Task.Text, EUIFont::Small)
        + SUI::MeasureText(FEditorTasks::GetStepText(Task), EUIFont::MonoSmall) + SUI::Scaled(10.0f + StripBarWidth + 10.0f)
        + (More.IsEmpty() ? 0.0f : SUI::MeasureText(More, EUIFont::Small) + SUI::Scaled(18.0f))
        + (Task.Cancel ? SUI::MeasureText("Cancel", EUIFont::Small) + SUI::Scaled(16.0f) : 0.0f) + SUI::Scaled(4.0f);
}

void SEditorStatusBar::DrawTasks()
{
    const TArray<FEditorTask>& Tasks = FEditorTasks::GetTasks(Editor.GetTaskData());
    const FEditorTask& Task = Tasks.Last();
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUIFontScope Font(EUIFont::Small);
    const SUICanvas Canvas("StatusBar.Tasks.Strip", {MeasureTasks(), SUI::Scaled(BarHeight - 6.0f)});
    const FVector2 Size = Canvas.GetSize();
    const float TextY = (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
    Canvas.FillRect({0.0f, 0.0f}, Size, Canvas.IsHovered() ? Colors.Hover : Colors.Raised, SUI::Scaled(3.0f));
    Canvas.StrokeRect({0.0f, 0.0f}, Size, Colors.PopupLine, 1.0f, SUI::Scaled(3.0f));

    // A dot, the text and the steps in mono
    float X = SUI::Scaled(8.0f);
    Canvas.FillCircle({X + SUI::Scaled(3.5f), Size.Y * 0.5f}, SUI::Scaled(3.5f), Colors.Accent);
    X += SUI::Scaled(7.0f + 6.0f);
    Canvas.Text({X, TextY}, Task.Text, Colors.Text);
    X += SUI::MeasureText(Task.Text, EUIFont::Small) + SUI::Scaled(10.0f);
    const FString Steps = FEditorTasks::GetStepText(Task);
    {
        const SUIFontScope Mono(EUIFont::MonoSmall);
        Canvas.Text({X, (Size.Y - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f}, Steps, Colors.TextFaint);
    }
    X += SUI::MeasureText(Steps, EUIFont::MonoSmall) + (Steps.IsEmpty() ? 0.0f : SUI::Scaled(10.0f));

    // The progress bar: 4 points of accent on its track
    const float BarY = (Size.Y - SUI::Scaled(4.0f)) * 0.5f;
    const float BarWidth = SUI::Scaled(StripBarWidth);
    Canvas.FillRect({X, BarY}, {X + BarWidth, BarY + SUI::Scaled(4.0f)}, Colors.Line, SUI::Scaled(2.0f));
    const float Fraction = FEditorTasks::GetFraction(Task);
    if (Fraction > 0.0f)
    {
        Canvas.FillRect({X, BarY}, {X + BarWidth * Fraction, BarY + SUI::Scaled(4.0f)}, Colors.Accent, SUI::Scaled(2.0f));
    }
    X += BarWidth + SUI::Scaled(10.0f);

    // How many more tasks run, in a chip
    if (Tasks.Num() > 1)
    {
        const FString More = FString::Format("+{}", Tasks.Num() - 1);
        const float Width = SUI::MeasureText(More, EUIFont::Small) + SUI::Scaled(10.0f);
        Canvas.FillRect({X, SUI::Scaled(2.0f)}, {X + Width, Size.Y - SUI::Scaled(2.0f)}, Colors.ChipNeutral, SUI::Scaled(3.0f));
        Canvas.Text({X + SUI::Scaled(5.0f), TextY}, More, Colors.ChipNeutralText);
        X += Width + SUI::Scaled(8.0f);
    }

    // Cancel, at the end; a click anywhere else opens the list
    bool bOverCancel = false;
    if (Task.Cancel)
    {
        const float Width = SUI::MeasureText("Cancel", EUIFont::Small) + SUI::Scaled(12.0f);
        bOverCancel = Canvas.IsHovered() && Canvas.GetMousePosition().X >= X;
        if (bOverCancel)
        {
            Canvas.FillRect({X, SUI::Scaled(2.0f)}, {X + Width, Size.Y - SUI::Scaled(2.0f)}, Colors.ControlActive, SUI::Scaled(3.0f));
        }
        Canvas.Text({X + SUI::Scaled(6.0f), TextY}, "Cancel", bOverCancel ? Colors.Text : Colors.TextMuted);
    }
    if (Canvas.WasClicked())
    {
        if (bOverCancel)
        {
            CancelTask(Task.Id);
        }
        else
        {
            SUI::OpenPopupMenu(ListId);
        }
    }
    SUI::Tooltip(bOverCancel ? FString("Stop this task") : FString("Every background task"));
}

void SEditorStatusBar::DrawTaskList()
{
    if (!SUI::BeginPopupMenu(ListId))
    {
        return;
    }
    SUI::TextInFont("Background tasks", EUIFont::Section, EUITone::Faint);
    const TArray<FEditorTask>& Tasks = FEditorTasks::GetTasks(Editor.GetTaskData());
    if (Tasks.IsEmpty())
    {
        SUI::TextInFont("Nothing runs in the background.", EUIFont::Small, EUITone::Muted);
    }
    for (int32 Index = 0; Index < Tasks.Num(); ++Index)
    {
        DrawTaskRow(Tasks[Index], SUI::Scaled(ListWidth), Index % 2 == 1);
    }
    SUI::EndPopupMenu();
}

void SEditorStatusBar::DrawTaskRow(const FEditorTask& Task, float Width, bool bAlternate)
{
    // As a progress notice: a dot, the text, the steps in mono and Cancel, then the bar under them
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUIFontScope Font(EUIFont::Small);
    const float Line = SUI::GetLineHeight(EUIFont::Small);
    const SUICanvas Canvas(FString::Format("StatusBar.Tasks.{}", Task.Id), {Width, Line + SUI::Scaled(19.0f)});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect({0.0f, 0.0f}, Size, bAlternate ? Colors.RowAlt : Colors.Raised, SUI::Scaled(3.0f));
    const float Top = SUI::Scaled(5.0f);
    Canvas.FillCircle({SUI::Scaled(12.5f), Top + Line * 0.5f}, SUI::Scaled(3.5f), Colors.Accent);
    Canvas.Text({SUI::Scaled(22.0f), Top}, Task.Text, Colors.Text);

    float Right = Size.X - SUI::Scaled(9.0f);
    bool bOverCancel = false;
    if (Task.Cancel)
    {
        const float CancelWidth = SUI::MeasureText("Cancel", EUIFont::Small);
        Right -= CancelWidth;
        bOverCancel = Canvas.IsHovered() && Canvas.GetMousePosition().X >= Right - SUI::Scaled(4.0f);
        Canvas.Text({Right, Top}, "Cancel", bOverCancel ? Colors.Text : Colors.TextMuted);
        Right -= SUI::Scaled(10.0f);
    }
    const FString Steps = FEditorTasks::GetStepText(Task);
    {
        const SUIFontScope Mono(EUIFont::MonoSmall);
        Canvas.Text({Right - SUI::MeasureText(Steps, EUIFont::MonoSmall), Top + (Line - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f},
            Steps, Colors.TextFaint);
    }

    const float BarY = Top + Line + SUI::Scaled(5.0f);
    const float BarEnd = Size.X - SUI::Scaled(9.0f);
    Canvas.FillRect({SUI::Scaled(9.0f), BarY}, {BarEnd, BarY + SUI::Scaled(4.0f)}, Colors.Line, SUI::Scaled(2.0f));
    const float Fraction = FEditorTasks::GetFraction(Task);
    if (Fraction > 0.0f)
    {
        Canvas.FillRect({SUI::Scaled(9.0f), BarY},
            {SUI::Scaled(9.0f) + (BarEnd - SUI::Scaled(9.0f)) * Fraction, BarY + SUI::Scaled(4.0f)}, Colors.Accent, SUI::Scaled(2.0f));
    }
    if (bOverCancel && Canvas.WasClicked())
    {
        CancelTask(Task.Id);
    }
}

void SEditorStatusBar::CancelTask(int32 Id)
{
    MCommandArguments Arguments;
    Arguments.Set("id", FString::Format("{}", Id));
    Editor.RunCommand("task.cancel", Arguments);
}
