#include "ProblemsPanel/Library/Problems.h"

#include "Editor.h"

const TArray<FSceneProblem>& FProblems::Get(MEditor& Editor)
{
    return Editor.GetProblems();
}

void FProblems::Select(MEditor& Editor, const FSceneProblem& Problem)
{
    Editor.Select(Problem.Entity);
}

TOptional<FString> FProblems::Fix(MEditor& Editor, const FSceneProblem& Problem)
{
    if (const TResult<FCommandResult> Fixed = Editor.GetCommands().RunLine(Problem.FixLine, EChangeSource::Editor); Fixed.IsError())
    {
        return Fixed.GetError().Message;
    }
    return {};
}
