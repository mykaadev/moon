#pragma once

#include "Authoring/Transactions/Types/TransactionsTypes.h"
#include "Core/CoreMinimal.h"

#include "Authoring/Transactions/Objects/MTransactions.h"

// Begins a transaction and ends it when it goes out of scope
class MScopedTransaction final
{
public: // Functions
    /** Begins a transaction titled Title */
    MScopedTransaction(MTransactions& InTransactions, FStringView Title, EChangeSource Source)
        : Transactions(InTransactions)
    {
        Transactions.Begin(Title, Source);
    }

    /** Ends it */
    ~MScopedTransaction() { Transactions.End(); }

    MScopedTransaction(const MScopedTransaction&) = delete;
    MScopedTransaction& operator=(const MScopedTransaction&) = delete;

private: // Variables
    /** The history */
    MTransactions& Transactions;
};
