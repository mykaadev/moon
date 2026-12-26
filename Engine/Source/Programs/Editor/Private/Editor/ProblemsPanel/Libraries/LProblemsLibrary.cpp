#include "Editor/ProblemsPanel/Libraries/LProblemsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"

const TArray<FSceneProblem>& LProblemsLibrary::Get(MEditor& Editor)
{
    FProblemsData& Data = GetData(Editor);
    const MSceneDocument& Document = Editor.GetActiveFile();
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    if (const FSceneKey Key = Document.MakeKey(Assets); Data.Key != Key)
    {
        Data.Problems = LSceneProblemsLibrary::Find(Document.GetWorld(), Document.GetTypes(), Assets);
        Data.Key = Key;
    }
    return Data.Problems;
}

int32 LProblemsLibrary::Count(MEditor& Editor)
{
    return Get(Editor).Num();
}

TArray<FProblemView> LProblemsLibrary::GetViews(MEditor& Editor)
{
    const TArray<FSceneProblem>& Problems = Get(Editor);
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

void LProblemsLibrary::Select(MEditor& Editor, int32 Index)
{
    const TArray<FSceneProblem>& Problems = Get(Editor);
    if (Index >= 0 && Index < Problems.Num())
    {
        Editor.Select(Problems[Index].Entity);
    }
}

TOptional<FString> LProblemsLibrary::Fix(MEditor& Editor, int32 Index)
{
    const TArray<FSceneProblem>& Problems = Get(Editor);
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

FProblemsData& LProblemsLibrary::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MProblemsTool>().Data;
}
