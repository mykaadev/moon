#pragma once

#include "Core/CoreMinimal.h"
#include "McpEditor/Assistants/Types/EAssistantUndo.h"

// Takes back what one request of an AI program changed
class LAssistantUndoLibrary final
{
public: // Functions
    LAssistantUndoLibrary() = delete;

    /** The time of the change that Undo would take back now when an AI program made it, or unset */
    [[nodiscard]] static TOptional<double> FindLastChange(const class MTransactions& History);

    /** Whether the changes made at Times can be taken back */
    [[nodiscard]] static EAssistantUndo GetState(const class MTransactions& History, TArrayView<const double> Times);
};
