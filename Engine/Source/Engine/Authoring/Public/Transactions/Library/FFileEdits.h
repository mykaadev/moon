#pragma once

#include "CoreMinimal.h"
#include "Transactions/TransactionsTypes.h"

// Changes of text files that undo can take back. A file that another program changed since then is left alone
//
//     // The file was just written
//     FFileEdits::Record(Transactions, "Change Danger", EChangeSource::Editor, {{Path, TextBefore, TextNow}});
class FFileEdits final
{
public: // Functions
    FFileEdits() = delete;

    /** Fails when a file of Edits does not hold the text before its change, or with bBack the one after it, any more */
    [[nodiscard]] static TResult<void> Check(const TArray<FFileEdit>& Edits, bool bBack);

    /** Writes the text after each of Edits, or with bBack the one before it; when a file cannot be written, the others
     *  go back as they were */
    [[nodiscard]] static TResult<void> Write(const TArray<FFileEdit>& Edits, bool bBack);

    /** Keeps Edits, already written, in Transactions as a change of their own titled Title. Those that changed nothing
     *  are left out, and nothing is kept when none did */
    static void Record(class MTransactions& Transactions, FStringView Title, EChangeSource Source, TArray<FFileEdit> Edits);
};
