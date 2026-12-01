#include "ProblemsPanel/Library/FProblems.h"

#include "MEditor.h"

int32 FProblems::Count(MEditor& Editor)
{
    return Editor.GetProblems().Num();
}

TArray<FProblemView> FProblems::GetViews(MEditor& Editor)
{
    const TArray<FSceneProblem>& Problems = Editor.GetProblems();
    TArray<FProblemView> Views;
    for (int32 Index = 0; Index < Problems.Num(); ++Index)
    {
        const FSceneProblem& Problem = Problems[Index];
        if (Problem.Entity.IsValid())
        {
            Views.Add({.Index = Index, .Name = FString(Problem.Entity.GetName()), .Detail = FString::Format("\xC2\xB7 {} {}", Problem.Path, Problem.Message), .FixLabel = Problem.FixLabel, .FixLine = Problem.FixLine});
        }
    }
    return Views;
}

void FProblems::Select(MEditor& Editor, int32 Index)
{
    const TArray<FSceneProblem>& Problems = Editor.GetProblems();
    if (Index >= 0 && Index < Problems.Num())
    {
        Editor.Select(Problems[Index].Entity);
    }
}

TOptional<FString> FProblems::Fix(MEditor& Editor, int32 Index)
{
    const TArray<FSceneProblem>& Problems = Editor.GetProblems();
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
