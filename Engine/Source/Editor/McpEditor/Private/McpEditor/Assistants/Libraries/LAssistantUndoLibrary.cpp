#include "McpEditor/Assistants/Libraries/LAssistantUndoLibrary.h"

#include "Authoring/Transactions/Objects/MHistory.h"

TArray<double> LAssistantUndoLibrary::FindChanges(const TArray<MHistory*>& Histories, double Since)
{
    TArray<double> Times;
    for (const MHistory* const History : Histories)
    {
        for (int32 Index = 0; Index < History->GetDoneCount(); ++Index)
        {
            const FTransactionInfo& Info = History->GetInfo(Index);
            if (Info.Source == EChangeSource::Assistant && Info.Time >= Since)
            {
                Times.Add(Info.Time);
            }
        }
    }
    return Times;
}

EAssistantUndo LAssistantUndoLibrary::GetState(const TArray<MHistory*>& Histories, TArrayView<const double> Times)
{
    int32 Found = 0;
    bool bNewest = true;
    for (const MHistory* const History : Histories)
    {
        bool bOther = false;
        for (int32 Index = History->GetDoneCount() - 1; Index >= 0; --Index)
        {
            const bool bOwn = Times.Contains(History->GetInfo(Index).Time);
            Found += bOwn ? 1 : 0;
            bNewest &= !bOwn || !bOther;
            bOther |= !bOwn;
        }
    }
    if (Found == 0)
    {
        return EAssistantUndo::Nothing;
    }
    return Found == Times.Num() && bNewest ? EAssistantUndo::Ready : EAssistantUndo::Covered;
}

TResult<void> LAssistantUndoLibrary::Undo(const TArray<MHistory*>& Histories, TArrayView<const double> Times)
{
    for (MHistory* const History : Histories)
    {
        while (History->CanUndo() && Times.Contains(History->GetInfo(History->GetDoneCount() - 1).Time))
        {
            ENGINE_RETURN_IF_ERROR(History->Undo());
        }
    }
    return {};
}
