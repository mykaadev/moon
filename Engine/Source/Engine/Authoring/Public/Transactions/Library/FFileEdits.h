#pragma once

#include "CoreMinimal.h"
#include "Transactions/TransactionsTypes.h"

// Text file changes that undo can take back; files changed by other programs are left alone
class FFileEdits final
{
public: // Functions
    FFileEdits() = delete;

    /** Fails when a file of Edits no longer holds its before text, or after with bBack */
    [[nodiscard]] static TResult<void> Check(const TArray<FFileEdit>& Edits, bool bBack);

    /** Writes each edit's after text, or its before text with bBack; failures restore the others */
    [[nodiscard]] static TResult<void> Write(const TArray<FFileEdit>& Edits, bool bBack);

    /** Writes After into the file at Path as a change titled Title, which undo takes back */
    [[nodiscard]] static TResult<void> Change(
        class MTransactions& Transactions, FStringView Title, EChangeSource Source, FStringView Path, FStringView After);

    /** Keeps already-written Edits in Transactions as a change titled Title */
    static void Record(class MTransactions& Transactions, FStringView Title, EChangeSource Source, TArray<FFileEdit> Edits);
};
