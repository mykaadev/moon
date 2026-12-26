#include "Editor/MainWindow/Tools/MEditorStatusBarTool.h"
#include "UI/Libraries/LUIStylesLibrary.h"

#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/MainWindow/Libraries/LMainWindowLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Tasks/Libraries/LEditorTasksLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The bar's height, in pixels before scaling
static constexpr float BarHeight = 22.0f;

// The width of the task list, in pixels before scaling
static constexpr float ListWidth = 320.0f;

// The id of the task list's popup
static constexpr FStringView ListId = "StatusBar.Tasks";

MEditorStatusBarTool::MEditorStatusBarTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
}

void MEditorStatusBarTool::DrawOverlay()
{
    if (!LUILibrary::BeginBottomBar("StatusBar", BarHeight, EUISurface::Chrome))
    {
        LUILibrary::EndBottomBar();
        return;
    }
    const FStatusBarView Status = LMainWindowLibrary::GetStatusBar(Editor);

    // What the editor does now, in a chip of its tone
    {
        const FUIChipColors Chip = LUIStylesLibrary::GetChipColors(LUILibrary::GetStyle(), Status.StateTone);
        const MUIFontScope Font(EUIFont::Small);
        const float Width = LUILibrary::MeasureText(Status.State, EUIFont::Small) + LUILibrary::Scaled(14.0f);
        const WUICanvasWidget Canvas("StatusBar.State", FVector2(Width, LUILibrary::Scaled(BarHeight - 6.0f)));
        const FVector2 Size = Canvas.GetSize();
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Chip.Background, LUILibrary::Scaled(3.0f));
        Canvas.Text(FVector2(LUILibrary::Scaled(7.0f), (Size.Y - LUILibrary::GetLineHeight(EUIFont::Small)) * 0.5f), Status.State, Chip.Text);
    }

    // The scene and its entities, then the background tasks, the build and the branch
    LUILibrary::SameLine(10.0f);
    LUILibrary::TextInFont(Status.Scene, EUIFont::Small, EUITone::Muted);
    DrawTasks();
    for (const TUniquePtr<MEditorTool>& Tool : Editor.GetTools())
    {
        Tool->DrawStatusItem();
    }
    const float EndWidth = LUILibrary::MeasureText(Status.BuildText, EUIFont::Small)
        + (Status.Branch.IsEmpty() ? 0.0f : LUILibrary::MeasureText(Status.Branch, EUIFont::MonoSmall) + LUILibrary::Scaled(30.0f))
        + LUILibrary::Scaled(8.0f);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(EndWidth);
    LUILibrary::TextInFont(Status.BuildText, EUIFont::Small, EUITone::Faint);
    LUILibrary::Tooltip("The configuration and the compiler that built this editor");
    if (!Status.Branch.IsEmpty())
    {
        LUILibrary::SameLine(16.0f);
        LUILibrary::TextInFont(Status.Branch, EUIFont::MonoSmall, EUITone::Muted);
        LUILibrary::Tooltip("The branch of the project's repository");
    }
    DrawTaskList();
    LUILibrary::EndBottomBar();
}

void MEditorStatusBarTool::DrawTasks()
{
    // The newest task, then how many more run; a click away from Cancel opens the list
    const TArray<FEditorTask>& Tasks = LEditorTasksLibrary::GetTasks(Editor);
    if (Tasks.IsEmpty())
    {
        return;
    }
    const FEditorTask& Task = Tasks.Last();
    LUILibrary::SameLine(16.0f);
    const EUITaskClick Click = LUILibrary::TaskProgress("StatusBar.Tasks.Strip", Task.Text, Task.Done, Task.Total, static_cast<bool>(Task.Cancel));
    LUILibrary::Tooltip("Every background task");
    if (Tasks.Num() > 1)
    {
        LUILibrary::SameLine(6.0f);
        LUILibrary::Tag(FString::Format("+{}", Tasks.Num() - 1), EUITone::Normal);
    }
    if (Click == EUITaskClick::Cancel)
    {
        CancelTask(Task.Id);
    }
    else if (Click == EUITaskClick::Row)
    {
        LUILibrary::OpenPopupMenu(ListId);
    }
}

void MEditorStatusBarTool::DrawTaskList()
{
    if (!LUILibrary::BeginPopupMenu(ListId))
    {
        return;
    }
    LUILibrary::TextInFont("Background tasks", EUIFont::Section, EUITone::Faint);
    const TArray<FEditorTask>& Tasks = LEditorTasksLibrary::GetTasks(Editor);
    if (Tasks.IsEmpty())
    {
        LUILibrary::TextInFont("Nothing runs in the background.", EUIFont::Small, EUITone::Muted);
    }
    for (const FEditorTask& Task : Tasks)
    {
        const FString Id = FString::Format("StatusBar.Tasks.{}", Task.Id);
        if (LUILibrary::TaskProgress(Id, Task.Text, Task.Done, Task.Total, static_cast<bool>(Task.Cancel), LUILibrary::Scaled(ListWidth)) == EUITaskClick::Cancel)
        {
            CancelTask(Task.Id);
        }
    }
    LUILibrary::EndPopupMenu();
}

void MEditorStatusBarTool::CancelTask(int32 Id)
{
    FCommandArguments Arguments;
    Arguments.SetArgument("id", FString::Format("{}", Id));
    Editor.RunCommand("task.cancel", Arguments);
}
