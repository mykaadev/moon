#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Editor/Objects/MEditor.h"
#include "UI/Types/FUIPanelGroups.h"

MProblemsTool::MProblemsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Panel(InEditor)
{
    // Its tab counts the problems
    FUIPanelDesc ProblemsPanel(FEditorPanels::Problems, "Problems");
    ProblemsPanel.Group = FUIPanelGroups::Scene;
    ProblemsPanel.bMainSection = true;
    ProblemsPanel.MenuOrder = 50;
    ProblemsPanel.Icon = EUIIcon::TriangleAlert;
    ProblemsPanel.DefaultDock = EUIDock::Bottom;
    ProblemsPanel.bOpenByDefault = true;
    ProblemsPanel.Draw = [this]()
    {
        Panel.Draw();
    };
    ProblemsPanel.GetCount = [this]()
    {
        return Count();
    };
    RegisterPanel(MoveTemp(ProblemsPanel));
}

const TArray<FSceneProblem>& MProblemsTool::Get()
{
    const MSceneDocument& Document = Editor.GetActiveFile();
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    if (const FSceneKey Key = Document.MakeKey(Assets); Data.Key != Key)
    {
        Data.Problems = LSceneProblemsLibrary::Find(Document.GetWorld(), Document.GetTypes(), Assets);
        Data.Key = Key;
    }
    return Data.Problems;
}

int32 MProblemsTool::Count()
{
    return Get().Num();
}

TArray<FProblemView> MProblemsTool::GetViews()
{
    const TArray<FSceneProblem>& Problems = Get();
    TArray<FProblemView> Views;
    for (int32 Index = 0; Index < Problems.Num(); ++Index)
    {
        const FSceneProblem& Problem = Problems[Index];
        if (Problem.Entity.IsValid())
        {
            FProblemView View;
            View.Index = Index;
            View.Name = FString(Problem.Entity.GetName());
            View.Detail = FString::Format("\xC2\xB7 {} {}", Problem.Path, Problem.Message);
            View.FixLabel = Problem.FixLabel;
            View.FixLine = Problem.FixLine;
            Views.Add(MoveTemp(View));
        }
    }
    return Views;
}

void MProblemsTool::Select(int32 Index)
{
    const TArray<FSceneProblem>& Problems = Get();
    if (Index >= 0 && Index < Problems.Num())
    {
        Editor.Select(Problems[Index].Entity);
    }
}

TOptional<FString> MProblemsTool::Fix(int32 Index)
{
    const TArray<FSceneProblem>& Problems = Get();
    if (Index < 0 || Index >= Problems.Num())
    {
        return FString("The problem is gone.");
    }
    if (const TResult<FCommandResult> Fixed = Editor.GetCommands().RunLine(Problems[Index].FixLine, EChangeSource::Editor); Fixed.IsError())
    {
        return Fixed.GetError().Message;
    }
    return {};
}
