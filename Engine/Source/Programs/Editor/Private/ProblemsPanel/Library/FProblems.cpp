#include "ProblemsPanel/Library/FProblems.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "MEditor.h"
#include "ProblemsPanel/MProblemsTool.h"
#include "Transactions/MTransactions.h"

const TArray<FSceneProblem>& FProblems::Get(MEditor& Editor)
{
    FProblemsData& Data = GetData(Editor);
    const MTransactions& Transactions = Editor.GetTransactions();
    MApplication& Application = Editor.GetApplication();
    const uint64 Frame = Application.GetFrameCount();
    // Searched again for another document, a change, or after a while for what the history does not see
    const MWorld* const World = &Transactions.GetWorld();
    if (Data.World != World || Data.ChangeCount != Transactions.GetChangeCount() || Frame >= Data.Frame + SearchFrames)
    {
        Data.Problems =
            FSceneProblems::Find(Transactions.GetWorld(), Application.GetComponentTypes(), Application.GetSubsystem<MAssetRegistry>());
        Data.World = World;
        Data.ChangeCount = Transactions.GetChangeCount();
        Data.Frame = Frame;
    }
    return Data.Problems;
}

int32 FProblems::Count(MEditor& Editor)
{
    return Get(Editor).Num();
}

TArray<FProblemView> FProblems::GetViews(MEditor& Editor)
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

void FProblems::Select(MEditor& Editor, int32 Index)
{
    const TArray<FSceneProblem>& Problems = Get(Editor);
    if (Index >= 0 && Index < Problems.Num())
    {
        Editor.Select(Problems[Index].Entity);
    }
}

TOptional<FString> FProblems::Fix(MEditor& Editor, int32 Index)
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

FProblemsData& FProblems::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MProblemsTool>().Data;
}
