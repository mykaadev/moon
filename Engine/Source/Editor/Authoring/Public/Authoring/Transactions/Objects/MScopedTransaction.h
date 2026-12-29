#pragma once

#include "Core/Commands/Interfaces/ICommandHistory.h"
#include "Core/CoreMinimal.h"

// Begins a transaction and ends it when it goes out of scope
class MScopedTransaction final
{
public: // Functions
    /** Begins a transaction titled Title */
    MScopedTransaction(ICommandHistory& InHistory, FStringView Title, EChangeSource Source)
        : History(InHistory)
    {
        History.Begin(Title, Source);
    }

    /** Ends it */
    ~MScopedTransaction() { History.End(); }

    MScopedTransaction(const MScopedTransaction&) = delete;
    MScopedTransaction& operator=(const MScopedTransaction&) = delete;

private: // Variables
    /** The history */
    ICommandHistory& History;
};
