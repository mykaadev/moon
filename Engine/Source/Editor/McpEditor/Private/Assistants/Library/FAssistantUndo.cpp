#include "Assistants/Library/FAssistantUndo.h"

#include "Transactions/MTransactions.h"

TOptional<double> FAssistantUndo::FindLastChange(const MTransactions& History)
{
    if (History.GetDoneCount() == 0)
    {
        return {};
    }
    const FTransactionInfo& Info = History.GetInfo(History.GetDoneCount() - 1);
    return Info.Source == EChangeSource::Assistant ? TOptional<double>(Info.Time) : TOptional<double>();
}

EAssistantUndo FAssistantUndo::GetState(const MTransactions& History, TArrayView<const double> Times)
{
    int32 Found = 0;
    bool bNewest = true;
    for (int32 Index = History.GetDoneCount() - 1; Index >= 0; --Index)
    {
        if (Times.Contains(History.GetInfo(Index).Time))
        {
            ++Found;
        }
        else if (Found < Times.Num())
        {
            bNewest = false;
        }
    }
    if (Found == 0)
    {
        return EAssistantUndo::Nothing;
    }
    return Found == Times.Num() && bNewest ? EAssistantUndo::Ready : EAssistantUndo::Covered;
}
