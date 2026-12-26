#include "Editor/ProblemsPanel/Widgets/WProblemsPanelWidget.h"

#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"

#include "Editor/Objects/MEditor.h"
#include "UI/Libraries/LUILibrary.h"

WProblemsPanelWidget::WProblemsPanelWidget(MEditor& InEditor)
    : Editor(InEditor)
{
}

void WProblemsPanelWidget::Draw()
{
    const TArray<FProblemView> Problems = Editor.GetTool<MProblemsTool>().GetViews();
    if (Problems.IsEmpty())
    {
        LUILibrary::Text("No problems.", EUITone::Faint);
        return;
    }
    for (const FProblemView& Problem : Problems)
    {
        LUILibrary::Icon(EUIIcon::TriangleAlert, EUITone::Warning);
        LUILibrary::SameLine();
        LUILibrary::TextInFont(Problem.Name, EUIFont::Strong);
        LUILibrary::SameLine(4.0f);
        LUILibrary::Text(Problem.Detail, EUITone::Muted);
        LUILibrary::SameLine();
        if (LUILibrary::Button(FString::Format("Select Entity##Problem{}", Problem.Index), EUIButton::Ghost))
        {
            Editor.GetTool<MProblemsTool>().Select(Problem.Index);
        }
        LUILibrary::Tooltip(FString::Format("Select Entity\nSelects {} so you can fix it.", Problem.Name));
        if (!Problem.FixLine.IsEmpty())
        {
            LUILibrary::SameLine();
            if (LUILibrary::Button(FString::Format("{}##Problem{}", Problem.FixLabel, Problem.Index), EUIButton::Outline))
            {
                if (const TOptional<FString> Error = Editor.GetTool<MProblemsTool>().Fix(Problem.Index))
                {
                    LUILibrary::Notify(EUINotify::Warning, Error.GetValue());
                }
            }
            LUILibrary::Tooltip(FString::Format("{}\nFixes it with the command {}", Problem.FixLabel, Problem.FixLine));
        }
    }
}
