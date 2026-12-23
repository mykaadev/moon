#pragma once

#include "CoreMinimal.h"
#include "Transactions/TransactionsTypes.h"

// Text file changes that undo can take back, an asset file's data or head; files changed by other programs are left alone
class FFileEdits final
{
public: // Functions
    FFileEdits() = delete;

    /** Fails when a file of Edits no longer holds its before text, or after with bBack */
    [[nodiscard]] static TResult<void> Check(const TArray<FFileEdit>& Edits, bool bBack);

    /**
     * Writes each edit's after text, or its before text with bBack; failures restore the others.
     * With Jobs it writes many files at the same time, and then each edit must be of another file
     */
    [[nodiscard]] static TResult<void> Write(const TArray<FFileEdit>& Edits, bool bBack, class MJobSystem* Jobs = nullptr);

    /** Writes After as the data of Entry, an asset of Assets, as a change titled Title, which undo takes back */
    [[nodiscard]] static TResult<void> Change(class MTransactions& Transactions, const class MAssetRegistry& Assets, FStringView Title,
        EChangeSource Source, const struct FAssetEntry& Entry, FStringView After);

    /**
     * Keeps already-written Edits in Transactions as a change titled Title. Undo and redo find the files of assets in Assets,
     * wherever they moved, and write with Jobs, as Write does
     */
    static void Record(class MTransactions& Transactions, FStringView Title, EChangeSource Source, TArray<FFileEdit> Edits,
        const class MAssetRegistry* Assets = nullptr, class MJobSystem* Jobs = nullptr);

    /** The text of Path that an edit changes: an asset file's head or data, or another file whole */
    [[nodiscard]] static TResult<FString> ReadPart(FStringView Path, bool bHead);

    /** Writes Text as the part of Path that ReadPart reads */
    [[nodiscard]] static TResult<void> WritePart(FStringView Path, bool bHead, FStringView Text);
};
