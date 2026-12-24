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

// The width of the task list, in pixels before scaling
static constexpr float ListWidth = 320.0f;

// The id of the task list's popup
static constexpr FStringView ListId = "StatusBar.Tasks";

SEditorStatusBar::SEditorStatusBar(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
}

void SEditorStatusBar::DrawOverlay()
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
        const SUICanvas Canvas("StatusBar.State", FVector2(Width, SUI::Scaled(BarHeight - 6.0f)));
        const FVector2 Size = Canvas.GetSize();
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Chip.Background, SUI::Scaled(3.0f));
        Canvas.Text(FVector2(SUI::Scaled(7.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f), Status.State, Chip.Text);
    }

    // The scene and its entities, then the background tasks, the build and the branch
    SUI::SameLine(10.0f);
    SUI::TextInFont(Status.Scene, EUIFont::Small, EUITone::Muted);
    DrawTasks();
    for (const TUniquePtr<MEditorTool>& Tool : Editor.GetTools())
    {
        Tool->DrawStatusItem();
    }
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
    DrawTaskList();
    SUI::EndBottomBar();
}

void SEditorStatusBar::DrawTasks()
{
    // The newest task, then how many more run; a click away from Cancel opens the list
    const TArray<FEditorTask>& Tasks = FEditorTasks::GetTasks(Editor);
    if (Tasks.IsEmpty())
    {
        return;
    }
    const FEditorTask& Task = Tasks.Last();
    SUI::SameLine(16.0f);
    const EUITaskClick Click = SUI::TaskProgress("StatusBar.Tasks.Strip", Task.Text, Task.Done, Task.Total, static_cast<bool>(Task.Cancel));
    SUI::Tooltip("Every background task");
    if (Tasks.Num() > 1)
    {
        SUI::SameLine(6.0f);
        SUI::Tag(FString::Format("+{}", Tasks.Num() - 1), EUITone::Normal);
    }
    if (Click == EUITaskClick::Cancel)
    {
        CancelTask(Task.Id);
    }
    else if (Click == EUITaskClick::Row)
    {
        SUI::OpenPopupMenu(ListId);
    }
}

void SEditorStatusBar::DrawTaskList()
{
    if (!SUI::BeginPopupMenu(ListId))
    {
        return;
    }
    SUI::TextInFont("Background tasks", EUIFont::Section, EUITone::Faint);
    const TArray<FEditorTask>& Tasks = FEditorTasks::GetTasks(Editor);
    if (Tasks.IsEmpty())
    {
        SUI::TextInFont("Nothing runs in the background.", EUIFont::Small, EUITone::Muted);
    }
    for (const FEditorTask& Task : Tasks)
    {
        const FString Id = FString::Format("StatusBar.Tasks.{}", Task.Id);
        if (SUI::TaskProgress(Id, Task.Text, Task.Done, Task.Total, static_cast<bool>(Task.Cancel), SUI::Scaled(ListWidth)) == EUITaskClick::Cancel)
        {
            CancelTask(Task.Id);
        }
    }
    SUI::EndPopupMenu();
}

void SEditorStatusBar::CancelTask(int32 Id)
{
    MCommandArguments Arguments;
    Arguments.SetArgument("id", FString::Format("{}", Id));
    Editor.RunCommand("task.cancel", Arguments);
}
