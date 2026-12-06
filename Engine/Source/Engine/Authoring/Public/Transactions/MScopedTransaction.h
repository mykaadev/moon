#pragma once

#include "CoreMinimal.h"
#include "Transactions/TransactionsTypes.h"

#include "Transactions/MTransactions.h"

// Begins a transaction and ends it when it goes out of scope
//
//     const MScopedTransaction Transaction(Transactions, "Delete Entities", EChangeSource::Editor);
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
