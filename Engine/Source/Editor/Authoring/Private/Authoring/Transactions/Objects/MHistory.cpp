#include "Authoring/Transactions/Objects/MHistory.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"

static constexpr FLogCategory LogHistory = FLogCategory("History");

MHistory::~MHistory()
{
    // A history closed mid-change leaves that change made but out of any history
    if (Depth > 0)
    {
        LLogLibrary::Warning(LogHistory, "'{}' is dropped from the history: the history closed before it ended.", Open.Info.Title);
    }
}

MHistory& MHistory::FromCommands(const MCommandRegistry& Commands)
{
    MHistory* const History = dynamic_cast<MHistory*>(Commands.GetHistory());
    ENGINE_CHECKF(History != nullptr, "The commands record into no MHistory. Give them one with SetHistory.");
    return *History;
}

void MHistory::Begin(FStringView Title, EChangeSource Source)
{
    if (Depth == 0)
    {
        Open = FRecord();
        Open.Info.Title = FString(Title);
        Open.Info.Source = Source;
        Open.Info.Time = static_cast<double>(LTraceLibrary::Now()) * 1.0e-9;
    }
    ++Depth;
}

void MHistory::AddStep(FTransactionStep Step, FAssetId Asset)
{
    if (Depth > 0)
    {
        Open.Steps.Add(MoveTemp(Step));
        Open.Info.Asset = Asset.IsValid() ? Asset : Open.Info.Asset;
    }
}

void MHistory::AddCommand(FStringView Line)
{
    if (Depth > 0)
    {
        Open.Info.Commands.Add(FString(Line));
    }
}

void MHistory::End()
{
    ENGINE_CHECKF(Depth > 0, "MHistory::End was called without Begin.");
    if (--Depth > 0)
    {
        return;
    }
    Open.Own = TakeOwn();
    if (Open.Steps.IsEmpty() && !Open.Own)
    {
        return;
    }
    Records.SetNum(DoneCount);
    Records.Add(MoveTemp(Open));
    if (Records.Num() > MaxTransactions)
    {
        Records.RemoveAt(0);
    }
    DoneCount = Records.Num();
    AddChange();
}

TResult<void> MHistory::Cancel()
{
    if (Depth == 0)
    {
        return {};
    }
    FRecord Dropped = MoveTemp(Open);
    Dropped.Own = TakeOwn();
    Open = FRecord();
    Open.Info.Title = Dropped.Info.Title;
    Open.Info.Source = Dropped.Info.Source;
    Open.Info.Time = Dropped.Info.Time;
    --Depth;
    if (Dropped.Steps.IsEmpty() && !Dropped.Own)
    {
        return {};
    }

    // A step that cannot be taken back stays made, which does not hold back the rest
    const TResult<void> Done = Run(Dropped, true);
    if (Done.IsError() && Dropped.Own)
    {
        Dropped.Own(true);
    }
    AddChange();
    return Done;
}

TResult<void> MHistory::Undo()
{
    while (Depth > 0)
    {
        End();
    }
    if (!CanUndo())
    {
        return MakeError("There is nothing to undo.");
    }
    ENGINE_RETURN_IF_ERROR(RunKept(DoneCount - 1, true));
    --DoneCount;
    AddChange();
    return {};
}

TResult<void> MHistory::Redo()
{
    if (Depth > 0 || !CanRedo())
    {
        return MakeError("There is nothing to redo.");
    }
    ENGINE_RETURN_IF_ERROR(RunKept(DoneCount, false));
    ++DoneCount;
    AddChange();
    return {};
}

void MHistory::Clear()
{
    Records.Clear();
    DoneCount = 0;
    ++ChangeCount;
}

TResult<void> MHistory::RunKept(int32 Index, bool bBack)
{
    const TResult<void> Done = Run(Records[Index], bBack);
    const auto IsLost = [bBack](const FTransactionStep& Step)
    {
        return Step.IsLost && Step.IsLost(bBack);
    };
    if (Done.IsError() && Records[Index].Steps.ContainsByPredicate(IsLost))
    {
        Records.RemoveAt(Index);
        DoneCount -= bBack ? 1 : 0;
    }
    return Done;
}

TResult<void> MHistory::Run(const FRecord& Record, bool bBack)
{
    const int32 Count = Record.Steps.Num();
    const auto RunStep = [&Record, bBack, Count](int32 Index, bool bStepBack)
    {
        const FTransactionStep& Step = Record.Steps[bBack ? Count - 1 - Index : Index];
        return bStepBack ? Step.Undo() : Step.Redo();
    };
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const TResult<void> Done = RunStep(Index, bBack);
        if (Done.IsOk())
        {
            continue;
        }
        for (int32 Earlier = Index - 1; Earlier >= 0; --Earlier)
        {
            (void)RunStep(Earlier, !bBack);
        }
        return Done;
    }
    if (Record.Own)
    {
        Record.Own(bBack);
    }
    return {};
}
