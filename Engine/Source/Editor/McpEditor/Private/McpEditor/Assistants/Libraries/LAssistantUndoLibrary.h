#pragma once

#include "Core/CoreMinimal.h"
#include "McpEditor/Assistants/Types/EAssistantUndo.h"

// Takes back what one request of an AI program changed
class LAssistantUndoLibrary final
{
public: // Functions
    LAssistantUndoLibrary() = delete;

    /** When an AI program made each of the done changes in Histories, from the time Since on */
    [[nodiscard]] static TArray<double> FindChanges(const TArray<class MHistory*>& Histories, double Since);

    /** Whether the changes made at Times can be taken back, each in the one of Histories that has it */
    [[nodiscard]] static EAssistantUndo GetState(const TArray<class MHistory*>& Histories, TArrayView<const double> Times);

    /** Takes back the changes made at Times, which are the newest ones of their histories */
    [[nodiscard]] static TResult<void> Undo(const TArray<class MHistory*>& Histories, TArrayView<const double> Times);
};
